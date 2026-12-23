"""Voice cues: the English page against the Japanese page, and every STORY cue against the sound files. python -I tools/vk3/voice_check.py"""
import sys,re,collections,os; sys.path.insert(0,'tools/vk3'); import tr_table as X
V=re.compile(r'<(?:STORY_[A-Za-z0-9_]*|VOICE_[A-Za-z0-9_]*)>')
st='external/nativ-win/ProjectNativ/library/decrypted/PCSG00307/recomp/fs/app0/finalizedPSP2/VK3/Sound/st'
files={f[:-4] for f in os.listdir(st)}
c=collections.Counter(); jt=set()
for r in X.rows():
    if not r['id'].startswith('m|'): continue
    j,e=r['jp'],r['en']; jj=V.findall(j); jt|=set(jj)
    if not e: c['untranslated with cues' if jj else 'untranslated']+=1; continue
    ee=V.findall(e); c['cues jp']+=len(jj); c['cues en']+=len(ee)
    if jj!=ee: c['lines differ']+=1; print('DIFF',r['id'],jj,ee)
    jp,ep=j.split('<PAGE>'),e.split('<PAGE>')
    for p in ep:
        if len(V.findall(p))>1: c['pages with 2+ cues']+=1
    # in the game the cue plays with its page: same page number, or the page was split
    if len(jp)==len(ep) and [V.findall(p) for p in jp]!=[V.findall(p) for p in ep]: c['cue on another page']+=1; print('PAGE',r['id'])
s=sorted(t[1:-1] for t in jt if t.startswith('<STORY'))
for t in s:
    b,n=t.rsplit('_V',1); f='%s_V%03d'%(b,int(n)-1)
    if f not in files: c['no file']+=1; print('NOFILE',t)
c['story cues jp']=len(s); used={'%s_V%03d'%(t.rsplit('_V',1)[0],int(t.rsplit('_V',1)[1])-1) for t in s}
c['files no text uses']=len([f for f in files if f.startswith('STORY') and f not in used])
print(collections.Counter(re.sub(r'_V\d+$','',f) for f in files if f.startswith('STORY') and f not in used).most_common(20)); print(dict(c))
# the same for the text the game runs (repatch/english, the official layer included)
g={}
for e in X.xbb.read(open('external/nativ-win/ProjectNativ/library/decrypted/PCSG00307/repatch/english/Data/Msg/Msg.xbb','rb').read()):
    for r in X.xbb.papa_records(e['data']):
        lab=X.T.label_of(r)
        if lab: g['m|%s|%s'%(e['name'],lab)]=r['fields'][2]
k=collections.Counter()
for r in X.rows():
    if not r['id'].startswith('m|'): continue
    a,b=V.findall(r['jp']),V.findall(g.get(r['id'],'')); k['lines']+=1; k['cues jp']+=len(a); k['cues game']+=len(b)
    if a!=b: k['differ']+=1; print('GAME',r['id'],a,b)
print('game',dict(k))
