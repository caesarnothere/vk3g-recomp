# Ghidra launched straight through Java, not through its .bat files: the .bat files and Ghidra's project
# paths break on characters such as '&' and are picky about quoting, and this way nothing depends on them.
# Uses the project's own JDK 25 (the system JAVA_HOME points at a JDK that no longer exists).
#
#   .\tools\ghidra.ps1                         Ghidra GUI (the GhidraMCP plugin serves http://127.0.0.1:8089)
#   .\tools\ghidra.ps1 headless <args...>      analyzeHeadless <project_dir> <project_name> [options]
#   .\tools\ghidra.ps1 mcp-server [args...]    GhidraMCP headless server on 127.0.0.1:8089 (no GUI);
#                                              default project: work\ghidra-projects\VK3
$ErrorActionPreference = 'Stop'
$P = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$G = "$P\external\ghidra"
$Java = "$P\external\jdk\bin\java.exe"
$env:JAVA_HOME = "$P\external\jdk"

# the JVM arguments Ghidra's launch.properties asks for (one per line from LaunchSupport)
$vmargs = @(& $Java -cp "$G\support\LaunchSupport.jar" LaunchSupport "$G" -vmargs | Where-Object { $_ -ne '' })
$vmargs += "-Duser.home=$env:USERPROFILE"
$cp = "$G\Ghidra\Framework\Utility\lib\Utility.jar"
$mode = if ($args.Count -gt 0) { $args[0] } else { 'gui' }
$rest = @($args | Select-Object -Skip 1)

switch ($mode) {
    'headless' {
        $mem = if ($env:GHIDRA_HEADLESS_MAXMEM) { $env:GHIDRA_HEADLESS_MAXMEM } else { '8G' }
        # (every -D/-XX literal quoted: unquoted, PowerShell splits '-Djava.awt.headless=true' at the dots)
        & $Java @vmargs "-Xmx$mem" '-XX:ParallelGCThreads=2' '-XX:CICompilerCount=2' '-Djava.awt.headless=true' `
            '-cp' $cp 'ghidra.Ghidra' 'ghidra.app.util.headless.AnalyzeHeadless' @rest
        exit $LASTEXITCODE
    }
    'mcp-server' {
        if ($rest.Count -eq 0) { $rest = @('--project', "$P\work\ghidra-projects\VK3.gpr") }
        & $Java @vmargs '-Xmx8G' '-Djava.awt.headless=true' '-Dapplication.name=GhidraMCP' `
            '-cp' $cp 'ghidra.Ghidra' 'com.xebyte.headless.GhidraMCPHeadlessServer' '--port' '8089' '--bind' '127.0.0.1' @rest
        exit $LASTEXITCODE
    }
    default {
        Start-Process -FilePath ($Java -replace 'java\.exe$', 'javaw.exe') -WorkingDirectory $G `
            -ArgumentList (@($vmargs + @('-cp', $cp, 'ghidra.Ghidra', 'ghidra.GhidraRun')) | ForEach-Object { '"' + $_ + '"' })
    }
}
