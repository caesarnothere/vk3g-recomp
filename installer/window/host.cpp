// The program a player starts: one window that shows page.html (WebView2, a part of Windows) and passes lines between it and
// app\core\window.py, which does the work. What only a window can do is done here: dialogs, dropped files, links, the shortcut.
//
//   <exe>                     the window
//   <exe> --play [flags]      the shortcut: the game at once, the window only when something went wrong
//   <exe> <command> ...       vk3setup's commands without a window, output and exit code passed on (game launchers)
//
// A line is text. From the page or from window.py, "@verb<tab>argument..." is for this program (see verb()); any other line
// of the page goes to window.py, any other line of window.py (JSON) to the page.
//
// WebView2's own loader is not used: it only finds the runtime and calls the one function below, and this way nothing has to
// be shipped. The interfaces are Microsoft's published ones, written out as far as they are needed (methods in their order).
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000007
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <string>
#include <vector>
using std::string; using std::wstring; using std::vector;

#define NAME L"Valhalla Knights 3 GOLD"
enum { WM_LINE = WM_APP + 1, WM_GONE, WM_AGAIN };

struct Token { __int64 v; };
#define NOT_USED(n) virtual HRESULT STDMETHODCALLTYPE n() = 0;
#define PAIR(n) NOT_USED(n) NOT_USED(n##_off)

struct Settings : IUnknown {
	NOT_USED(gScript) NOT_USED(pScript) NOT_USED(gMsg) NOT_USED(pMsg) NOT_USED(gDlg)
	virtual HRESULT STDMETHODCALLTYPE Dialogs(BOOL) = 0;
	NOT_USED(gStatus)
	virtual HRESULT STDMETHODCALLTYPE StatusBar(BOOL) = 0;
	NOT_USED(gDev)
	virtual HRESULT STDMETHODCALLTYPE DevTools(BOOL) = 0;
	NOT_USED(gMenus)
	virtual HRESULT STDMETHODCALLTYPE ContextMenus(BOOL) = 0;
	NOT_USED(gHost) NOT_USED(pHost) NOT_USED(gZoom)
	virtual HRESULT STDMETHODCALLTYPE ZoomControl(BOOL) = 0;
};
struct View : IUnknown {
	virtual HRESULT STDMETHODCALLTYPE GetSettings(Settings **) = 0;
	NOT_USED(source) NOT_USED(navigate)
	virtual HRESULT STDMETHODCALLTYPE NavigateToString(LPCWSTR) = 0;
	PAIR(navStarting) PAIR(content) PAIR(sourceChanged) PAIR(history) PAIR(navDone) PAIR(frameNav) PAIR(frameDone) PAIR(dialog) PAIR(permission)
	virtual HRESULT STDMETHODCALLTYPE OnProcessFailed(IUnknown *, Token *) = 0;
	NOT_USED(failed_off) NOT_USED(addScript) NOT_USED(removeScript) NOT_USED(execScript) NOT_USED(capture) NOT_USED(reload)
	virtual HRESULT STDMETHODCALLTYPE PostJson(LPCWSTR) = 0;
	NOT_USED(postString)
	virtual HRESULT STDMETHODCALLTYPE OnMessage(IUnknown *, Token *) = 0;
};
struct Controller : IUnknown {
	NOT_USED(gVisible)
	virtual HRESULT STDMETHODCALLTYPE Visible(BOOL) = 0;
	NOT_USED(gBounds)
	virtual HRESULT STDMETHODCALLTYPE Bounds(RECT) = 0;
	NOT_USED(gZoom) NOT_USED(pZoom) PAIR(zoomChanged) NOT_USED(boundsZoom)
	virtual HRESULT STDMETHODCALLTYPE MoveFocus(int) = 0;
	PAIR(moveFocus) PAIR(gotFocus) PAIR(lostFocus) PAIR(accelerator) NOT_USED(gParent) NOT_USED(pParent)
	virtual HRESULT STDMETHODCALLTYPE Moved() = 0;
	virtual HRESULT STDMETHODCALLTYPE Close() = 0;
	virtual HRESULT STDMETHODCALLTYPE GetView(View **) = 0;
};
struct Environment : IUnknown { virtual HRESULT STDMETHODCALLTYPE CreateController(HWND, IUnknown *) = 0; };
struct MessageArgs : IUnknown {
	NOT_USED(source) NOT_USED(json)
	virtual HRESULT STDMETHODCALLTYPE Text(LPWSTR *) = 0;
};
struct Objects : IUnknown {
	virtual HRESULT STDMETHODCALLTYPE Count(UINT32 *) = 0;
	virtual HRESULT STDMETHODCALLTYPE At(UINT32, IUnknown **) = 0;
};
struct MessageArgs2 : MessageArgs { virtual HRESULT STDMETHODCALLTYPE GetObjects(Objects **) = 0; };
struct FileObject : IUnknown { virtual HRESULT STDMETHODCALLTYPE Path(LPWSTR *) = 0; };
struct FailedArgs : IUnknown { virtual HRESULT STDMETHODCALLTYPE Kind(int *) = 0; };
static const GUID IID_MessageArgs2 = {0x06fc7ab7, 0xc90c, 0x4297, {0x93, 0x89, 0x33, 0xca, 0x01, 0xcf, 0x6d, 0x5e}};
static const GUID IID_OnEnvironment = {0x4e8a3389, 0xc9d8, 0x4bd2, {0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d}};
static const GUID IID_OnController = {0x6c4819f3, 0xc9b7, 0x4260, {0x81, 0x27, 0xc9, 0xf5, 0xbd, 0xe7, 0xf6, 0x8c}};
static const GUID IID_OnMessage = {0x57213f19, 0x00e6, 0x49fa, {0x8e, 0x07, 0x89, 0x8e, 0xa0, 0x1e, 0xcb, 0xd2}};
static const GUID IID_OnFailed = {0x79e0aea4, 0x990b, 0x42d9, {0xaa, 0x1d, 0x0f, 0xcc, 0x2e, 0x5b, 0xc7, 0xf1}};
static const GUID IID_FileObject = {0xf2c19559, 0x6bc1, 0x4583, {0xa7, 0x57, 0x90, 0x02, 0x1b, 0xe9, 0xaf, 0xec}};

// every handler has the one method Invoke(A, B)
template <class A, class B> struct Handler : IUnknown {
	LONG refs = 1; HRESULT (*fn)(A, B); GUID own;
	Handler(HRESULT (*f)(A, B), const GUID &id) : fn(f), own(id) {}
	HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **out) override {
		if (id == IID_IUnknown || id == own) { *out = this; AddRef(); return S_OK; }
		*out = nullptr; return E_NOINTERFACE;
	}
	ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); }
	ULONG STDMETHODCALLTYPE Release() override { LONG n = InterlockedDecrement(&refs); if (!n) delete this; return n; }
	virtual HRESULT STDMETHODCALLTYPE Invoke(A a, B b) { return fn(a, b); }
};
template <class A, class B> static IUnknown *handler(HRESULT (*f)(A, B), const GUID &id) { return new Handler<A, B>(f, id); }

static HWND win;
static Controller *ctl;
static View *view;
static HANDLE toCore, core;
static wstring dir, exe, problem, cache;
static vector<string> waiting;      // the core's lines from before the page was there
static bool pageReady, wantWindow, creating;

static wstring wide(const string &s) {
	int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
	wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w;
}
static string utf8(const wstring &w) {
	int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
	string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr); return s;
}
static wstring quoted(const wstring &s) {      // as JSON
	wstring o = L"\"";
	for (wchar_t c : s) {
		if (c == L'"' || c == L'\\') { o += L'\\'; o += c; }
		else if (c < 32) { wchar_t b[8]; swprintf(b, 8, L"\\u%04x", c); o += b; }
		else o += c;
	}
	return o + L"\"";
}
static vector<wstring> split(const wstring &s) {
	vector<wstring> v(1);
	for (wchar_t c : s) if (c == L'\t') v.emplace_back(); else v.back() += c;
	return v;
}
static wstring arg(const vector<wstring> &a, size_t i) { return i < a.size() ? a[i] : wstring(); }
static bool isFile(const wstring &p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static wstring readText(const wstring &p) {
	HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (f == INVALID_HANDLE_VALUE) return L"";
	string s(GetFileSize(f, nullptr), 0); DWORD n = 0; ReadFile(f, &s[0], (DWORD)s.size(), &n, nullptr); CloseHandle(f);
	return wide(s);
}
static void note(const wstring &t) {      // cache\window.log: what went wrong with the window itself
	HANDLE f = CreateFileW((cache + L"\\window.log").c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
	if (f == INVALID_HANDLE_VALUE) return;
	string s = utf8(t) + "\r\n"; DWORD n; WriteFile(f, s.data(), (DWORD)s.size(), &n, nullptr); CloseHandle(f);
}
static int box(const wstring &t, UINT kind) {
	if (GetEnvironmentVariableW(L"VK3_WINDOW_AWAY", nullptr, 0)) { note(L"message: " + t); return IDNO; }      // (our checks: nothing over the user's screen)
	return MessageBoxW(win, t.c_str(), NAME, kind | MB_SETFOREGROUND);
}

static void tell(const wstring &line) {      // to the core
	string s = utf8(line) + "\n"; DWORD n;
	if (toCore) WriteFile(toCore, s.data(), (DWORD)s.size(), &n, nullptr);
}
static void post(const wstring &json) { if (view) view->PostJson(json.c_str()); }
static void postPaths(const wchar_t *event, const wstring &tok, const vector<wstring> &paths) {
	wstring j = wstring(L"{\"event\":\"") + event + L"\",\"token\":" + quoted(tok) + L",\"paths\":[";
	for (size_t i = 0; i < paths.size(); i++) j += (i ? L"," : L"") + quoted(paths[i]);
	post(j + L"]}");
}

static void pick(const wstring &tok, const wstring &kind, const wstring &title) {
	IFileOpenDialog *d;
	if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&d)))) return;
	DWORD o; d->GetOptions(&o); o |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT;
	if (kind == L"folder") o |= FOS_PICKFOLDERS; else o |= FOS_FILEMUSTEXIST;
	if (kind == L"files") o |= FOS_ALLOWMULTISELECT;
	d->SetOptions(o); d->SetTitle(title.c_str());
	COMDLG_FILTERSPEC copy[] = {{L"Copies and archives", L"*.zip;*.vpk;*.7z;*.rar;*.001;*.pkg;*.rif;*.bin"}, {L"All files", L"*.*"}},
		fw[] = {{L"PS Vita firmware", L"*.PUP;*.zip;*.7z;*.rar"}, {L"All files", L"*.*"}}, lic[] = {{L"Licences", L"*.bin;*.rif;*.txt"}, {L"All files", L"*.*"}};
	if (kind != L"folder") d->SetFileTypes(2, kind == L"firmware" ? fw : kind == L"licence" ? lic : copy);
	vector<wstring> got; IShellItemArray *all;
	if (SUCCEEDED(d->Show(win)) && SUCCEEDED(d->GetResults(&all))) {
		DWORD n = 0; all->GetCount(&n);
		for (DWORD i = 0; i < n; i++) {
			IShellItem *it; LPWSTR p;
			if (FAILED(all->GetItemAt(i, &it))) continue;
			if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { got.push_back(p); CoTaskMemFree(p); }
			it->Release();
		}
		all->Release();
	}
	d->Release();
	if (!got.empty()) postPaths(L"picked", tok, got);
}
static void shortcut(const wstring &target, const wstring &icon) {      // -> the core: where it is, or nothing
	LPWSTR desk; wstring at;
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &desk))) { at = wstring(desk) + L"\\" NAME L".lnk"; CoTaskMemFree(desk); }
	IShellLinkW *l; IPersistFile *f; HRESULT r = E_FAIL;
	if (!at.empty() && SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&l)))) {
		l->SetPath(target.c_str()); l->SetArguments(L"--play"); l->SetIconLocation(isFile(icon) ? icon.c_str() : target.c_str(), 0);
		l->SetWorkingDirectory(target.substr(0, target.rfind(L'\\')).c_str());
		if (SUCCEEDED(l->QueryInterface(IID_PPV_ARGS(&f)))) { r = f->Save(at.c_str(), TRUE); f->Release(); }
		l->Release();
	}
	tell(L"{\"do\":\"shortcut-made\",\"file\":" + quoted(SUCCEEDED(r) ? at : L"") + L",\"target\":" + quoted(target) + L"}");
}
static void showFile(const wstring &p) {
	PIDLIST_ABSOLUTE id = ILCreateFromPathW(p.c_str());
	if (id) { SHOpenFolderAndSelectItems(id, 0, nullptr, 0); ILFree(id); }
}

static void createView();
static void showWindow() {
	wantWindow = true;
	if (!ctl) createView();
	if (GetEnvironmentVariableW(L"VK3_WINDOW_AWAY", nullptr, 0)) {      // (our checks: off the screen, nobody's work is covered)
		SetWindowPos(win, nullptr, -20000, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); ShowWindow(win, SW_SHOWNOACTIVATE);
	}
	else { ShowWindow(win, IsIconic(win) ? SW_RESTORE : SW_SHOW); SetForegroundWindow(win); }
	if (ctl) ctl->Visible(TRUE);
}
static void verb(const wstring &line) {
	auto a = split(line); const wstring v = a[0];
	if (v == L"@ready") {
		pageReady = true;
		for (auto &s : waiting) post(wide(s));
		waiting.clear(); tell(L"{\"do\":\"state\"}");
		if (ctl) ctl->MoveFocus(0);
	}
	else if (v == L"@pick") pick(arg(a, 1), arg(a, 2), arg(a, 3));
	else if (v == L"@url") { if (arg(a, 1).rfind(L"https://", 0) == 0) ShellExecuteW(win, L"open", arg(a, 1).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
	else if (v == L"@show") showFile(arg(a, 1));
	else if (v == L"@open") ShellExecuteW(win, L"explore", arg(a, 1).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
	else if (v == L"@shortcut") shortcut(arg(a, 1), arg(a, 2));
	else if (v == L"@problem") problem = arg(a, 1) + L"\n\n" + arg(a, 2);
	else if (v == L"@hide") ShowWindow(win, SW_HIDE);
	else if (v == L"@unhide") showWindow();
	else if (v == L"@quit") DestroyWindow(win);
}

static HRESULT onMessage(View *, MessageArgs *a) {
	LPWSTR t;
	if (FAILED(a->Text(&t))) return S_OK;
	wstring s = t; CoTaskMemFree(t);
	if (s == L"@drop") {      // files dropped on the page: their places are only given this way
		MessageArgs2 *b; Objects *o; vector<wstring> got;
		if (SUCCEEDED(a->QueryInterface(IID_MessageArgs2, (void **)&b))) {
			if (SUCCEEDED(b->GetObjects(&o)) && o) {
				UINT32 n = 0; o->Count(&n);
				for (UINT32 i = 0; i < n; i++) {
					IUnknown *u; FileObject *f; LPWSTR p;
					if (FAILED(o->At(i, &u)) || !u) continue;
					if (SUCCEEDED(u->QueryInterface(IID_FileObject, (void **)&f))) {
						if (SUCCEEDED(f->Path(&p))) { got.push_back(p); CoTaskMemFree(p); }
						f->Release();
					}
					u->Release();
				}
				o->Release();
			}
			b->Release();
		}
		if (!got.empty()) postPaths(L"picked", L"drop", got);
	}
	else if (!s.empty() && s[0] == L'@') verb(s);
	else tell(s);
	return S_OK;
}
static HRESULT onFailed(View *, FailedArgs *a) {      // the page's process ended: a new one
	int k = 9; a->Kind(&k);
	if (k <= 1) PostMessageW(win, WM_AGAIN, 0, 0);
	return S_OK;
}
static void fit() { if (ctl) { RECT r; GetClientRect(win, &r); ctl->Bounds(r); } }

static wstring runtimeDll();
static int tries;
static void noView(HRESULT r = E_FAIL) {
	creating = false;
	if (!runtimeDll().empty() && !GetEnvironmentVariableW(L"VK3_NO_WEBVIEW", nullptr, 0)) {      // it is there, but did not start: parts of one that was ended by force may still hold its folder (ERROR_BUSY)
		wchar_t code[16]; swprintf(code, 16, L"0x%08X", (unsigned)r); note(L"the page did not start: " + wstring(code));
		if (tries++ < 20) { SetTimer(win, 7, 500, nullptr); return; }
		if (problem.empty()) {
			box(L"The window could not start (Microsoft Edge WebView2, error " + wstring(code) + L").\n\nRestart the PC, then start this program again.\n\n"
			    L"(vk3setup.cmd in this folder does the same from a command line.)", MB_ICONWARNING);
			DestroyWindow(win); return;
		}
	}
	if (!problem.empty()) { box(problem, MB_ICONWARNING); DestroyWindow(win); return; }
	if (box(L"This window needs Microsoft Edge WebView2, a part of Windows that is missing on this PC.\n\nOpen Microsoft's download page?\n\n"
	        L"(Without it, vk3setup.cmd in this folder does the same from a command line.)", MB_ICONWARNING | MB_YESNO) == IDYES)
		ShellExecuteW(nullptr, L"open", L"https://developer.microsoft.com/microsoft-edge/webview2/consumer/", nullptr, nullptr, SW_SHOWNORMAL);
	DestroyWindow(win);
}
static HRESULT onController(HRESULT r, Controller *c) {
	creating = false;
	if (FAILED(r) || !c) { noView(r); return S_OK; }
	tries = 0;
	ctl = c; ctl->AddRef(); ctl->GetView(&view);
	Settings *s;
	if (SUCCEEDED(view->GetSettings(&s))) { s->DevTools(FALSE); s->ContextMenus(FALSE); s->ZoomControl(FALSE); s->StatusBar(FALSE); s->Dialogs(FALSE); s->Release(); }
	Token t; IUnknown *h = handler<View *, MessageArgs *>(onMessage, IID_OnMessage); view->OnMessage(h, &t); h->Release();
	h = handler<View *, FailedArgs *>(onFailed, IID_OnFailed); view->OnProcessFailed(h, &t); h->Release();
	fit(); view->NavigateToString(readText(dir + L"\\app\\window\\page.html").c_str());
	return S_OK;
}
static HRESULT onEnvironment(HRESULT r, Environment *e) {
	if (FAILED(r) || !e) { noView(r); return S_OK; }
	IUnknown *h = handler<HRESULT, Controller *>(onController, IID_OnController);
	if (FAILED(r = e->CreateController(win, h))) noView(r);
	h->Release(); return S_OK;
}
static wstring runtimeDll() {
	for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER}) {
		wchar_t p[MAX_PATH * 2]; DWORD n = sizeof p;
		if (!RegGetValueW(root, L"SOFTWARE\\Microsoft\\EdgeUpdate\\ClientState\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}", L"EBWebView",
		                  RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, nullptr, p, &n)) {
			wstring d = wstring(p) + L"\\EBWebView\\x64\\EmbeddedBrowserWebView.dll";
			if (isFile(d)) return d;
		}
	}
	return L"";
}
static void createView() {
	if (creating) return;
	creating = true; pageReady = false;
	typedef HRESULT(STDMETHODCALLTYPE * Create)(bool, int, LPCWSTR, IUnknown *, IUnknown *);
	wstring dll = GetEnvironmentVariableW(L"VK3_NO_WEBVIEW", nullptr, 0) ? L"" : runtimeDll();      // (the variable: to test this case)
	HMODULE m = dll.empty() ? nullptr : LoadLibraryW(dll.c_str());
	Create make = m ? (Create)(void *)GetProcAddress(m, "CreateWebViewEnvironmentWithOptionsInternal") : nullptr;
	if (!make) { noView(); return; }
	wstring data = cache + L"\\window";      // the browser's own files: with the program, or in the temporary folder
	wstring other = tries / 4 ? std::to_wstring(tries / 4 + 1) : L"";      // (held for 2 seconds: another one, nothing of ours is kept there)
	data += other;
	SHCreateDirectoryExW(nullptr, data.c_str(), nullptr);
	wstring t = data + L"\\.write-test"; HANDLE f = CreateFileW(t.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
	if (f == INVALID_HANDLE_VALUE) { wchar_t p[MAX_PATH]; GetTempPathW(MAX_PATH, p); data = wstring(p) + L"vk3setup-window" + other; } else CloseHandle(f);
	IUnknown *h = handler<HRESULT, Environment *>(onEnvironment, IID_OnEnvironment);
	HRESULT r = make(true, 0, data.c_str(), nullptr, h);
	if (FAILED(r)) noView(r);
	h->Release();
}

static wstring quoteArg(const wstring &a) {
	wstring o = L"\""; int bs = 0;
	for (wchar_t c : a) {
		if (c == L'\\') { bs++; o += c; continue; }
		if (c == L'"') { o.append(bs + 1, L'\\'); }
		bs = 0; o += c;
	}
	o.append(bs, L'\\'); return o + L"\"";
}
static bool startCore(const wchar_t *script, const vector<wstring> &args, HANDLE in, HANDLE out, PROCESS_INFORMATION &pi) {
	wstring cmd = quoteArg(dir + L"\\app\\python\\python.exe") + L" -I -X utf8 -B " + quoteArg(dir + L"\\app\\core\\" + script);
	for (auto &a : args) cmd += L" " + quoteArg(a);
	// (a command keeps the folder it was given from: its paths may be relative)
	STARTUPINFOW si = {sizeof si}; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = in; si.hStdOutput = si.hStdError = out;
	return CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, in ? dir.c_str() : nullptr, &si, &pi);
}
static DWORD WINAPI reader(void *h) {
	string buf; char b[65536]; DWORD n;
	while (ReadFile((HANDLE)h, b, sizeof b, &n, nullptr) && n) {
		buf.append(b, n);
		for (size_t e; (e = buf.find('\n')) != string::npos; buf.erase(0, e + 1)) {
			string s = buf.substr(0, e);
			while (!s.empty() && s.back() == '\r') s.pop_back();
			if (!s.empty()) PostMessageW(win, WM_LINE, 0, (LPARAM) new string(s));
		}
	}
	PostMessageW(win, WM_GONE, 0, 0); return 0;
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
	switch (m) {
	case WM_SIZE: if (ctl) ctl->Visible(wp != SIZE_MINIMIZED); fit(); return 0;
	case WM_MOVE: if (ctl) ctl->Moved(); return 0;
	case WM_SETFOCUS: if (ctl) ctl->MoveFocus(0); return 0;
	case WM_GETMINMAXINFO: { int d = GetDpiForWindow(w); ((MINMAXINFO *)lp)->ptMinTrackSize = {MulDiv(660, d, 96), MulDiv(480, d, 96)}; return 0; }
	case WM_DPICHANGED: { RECT *r = (RECT *)lp; SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); return 0; }
	case WM_LINE: {
		string *s = (string *)lp;
		if ((*s)[0] == '@') verb(wide(*s)); else if ((*s)[0] == '{') { if (pageReady) post(wide(*s)); else waiting.push_back(*s); }
		delete s; return 0;
	}
	case WM_TIMER: if (wp == 7) { KillTimer(w, 7); if (!ctl) createView(); } return 0;
	case WM_AGAIN:
		if (view) { view->Release(); view = nullptr; }
		if (ctl) { ctl->Close(); ctl->Release(); ctl = nullptr; }
		createView(); return 0;
	case WM_GONE:      // window.py ended by itself: only when it is broken
		if (IsWindowVisible(w) || wantWindow) box(L"The installer stopped on an error of its own. Unpack the .zip again over this folder, then start it again.", MB_ICONERROR);
		DestroyWindow(w); return 0;
	case WM_DESTROY:
		if (toCore) { HANDLE h = toCore; toCore = nullptr; CloseHandle(h); }      // its input ends: it stops what it runs, and ends
		if (ctl) { ctl->Close(); ctl = nullptr; }
		PostQuitMessage(0); return 0;
	}
	return DefWindowProcW(w, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
	wchar_t me[32768]; GetModuleFileNameW(nullptr, me, 32768); exe = me; dir = exe.substr(0, exe.rfind(L'\\'));
	wchar_t given[32768]; DWORD g = GetEnvironmentVariableW(L"RECOMPLAUNCHER_DATA", given, 32768);      // (a launcher's folder for all a game makes; common.py home())
	cache = (g && g < 32768 ? wstring(given) : isFile(dir + L"\\recompdata\\install.json") ? dir + L"\\recompdata" : dir) + L"\\cache";
	int argc; LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc); vector<wstring> args(argv + 1, argv + argc);
	if (!isFile(dir + L"\\app\\python\\python.exe") || !isFile(dir + L"\\app\\core\\window.py"))
		return box(L"The rest of the program is not beside this file.\n\nUnpack the whole .zip into a folder, then start it from there.", MB_ICONWARNING), 1;
	bool playing = !args.empty() && args[0] == L"--play";
	if (!args.empty() && !playing) {      // a command without a window
		PROCESS_INFORMATION pi; HANDLE o = GetStdHandle(STD_OUTPUT_HANDLE);
		if (o) SetHandleInformation(o, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
		// ended from outside, it takes its work with it (as core/common.py die_together does)
		JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim = {}; lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_BREAKAWAY_OK;
		HANDLE job = CreateJobObjectW(nullptr, nullptr); SetInformationJobObject(job, JobObjectExtendedLimitInformation, &lim, sizeof lim); AssignProcessToJobObject(job, GetCurrentProcess());
		if (!startCore(L"vk3setup.py", args, nullptr, o, pi)) return 3;
		WaitForSingleObject(pi.hProcess, INFINITE); DWORD c = 3; GetExitCodeProcess(pi.hProcess, &c); return (int)c;
	}
	CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	WNDCLASSEXW wc = {sizeof wc}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"VK3GoldWindow";
	wc.hbrBackground = CreateSolidBrush(RGB(0x11, 0x13, 0x18)); wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); RegisterClassExW(&wc);
	if (!playing) {      // one window for a folder: the open one comes forward
		wstring id = exe; CharLowerBuffW(&id[0], (DWORD)id.size()); for (auto &c : id) if (c == L'\\') c = L'/';
		CreateMutexW(nullptr, FALSE, (L"Local\\vk3-window-" + id.substr(id.size() > 200 ? id.size() - 200 : 0)).c_str());
		if (GetLastError() == ERROR_ALREADY_EXISTS) {
			for (HWND w = nullptr; (w = FindWindowExW(nullptr, w, wc.lpszClassName, nullptr));) if (IsWindowVisible(w)) { if (IsIconic(w)) ShowWindow(w, SW_RESTORE); SetForegroundWindow(w); return 0; }
		}
	}
	POINT at; GetCursorPos(&at); MONITORINFO mi = {sizeof mi}; GetMonitorInfoW(MonitorFromPoint(at, MONITOR_DEFAULTTOPRIMARY), &mi);
	wstring title = readText(dir + L"\\app\\version.txt");      // its first line: the version
	title = NAME L": The Complete PC Overhaul, v" + title.substr(0, title.find_first_of(L"\r\n"));
	win = CreateWindowExW(GetEnvironmentVariableW(L"VK3_WINDOW_AWAY", nullptr, 0) ? WS_EX_TOOLWINDOW : 0, wc.lpszClassName, title.c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, mi.rcWork.left, mi.rcWork.top, 400, 300, nullptr, nullptr, inst, nullptr);
	int dpi = GetDpiForWindow(win); RECT r = {0, 0, MulDiv(860, dpi, 96), MulDiv(760, dpi, 96)};
	AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
	int ww = mi.rcWork.right - mi.rcWork.left, wh = mi.rcWork.bottom - mi.rcWork.top, W = std::min((int)(r.right - r.left), ww), H = std::min((int)(r.bottom - r.top), wh);
	SetWindowPos(win, nullptr, mi.rcWork.left + (ww - W) / 2, mi.rcWork.top + (wh - H) / 2, W, H, SWP_NOZORDER | SWP_NOACTIVATE);
	BOOL on = TRUE; DwmSetWindowAttribute(win, 20, &on, sizeof on);      // a dark title bar, in the page's colour (Windows 11)
	COLORREF bg = RGB(0x11, 0x13, 0x18); DwmSetWindowAttribute(win, 35, &bg, sizeof bg);

	SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE}; HANDLE inR, inW, outR, outW; PROCESS_INFORMATION pi;
	CreatePipe(&inR, &inW, &sa, 0); CreatePipe(&outR, &outW, &sa, 0);
	SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0); SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);
	if (!startCore(L"window.py", args, inR, outW, pi)) return box(L"Windows did not let the installer start its own program (app\\python\\python.exe). Check the antivirus.", MB_ICONERROR), 3;
	CloseHandle(inR); CloseHandle(outW); toCore = inW; core = pi.hProcess;
	CloseHandle(CreateThread(nullptr, 0, reader, outR, 0, nullptr));
	if (!playing) showWindow();
	MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
	WaitForSingleObject(core, 5000);
	return 0;
}
