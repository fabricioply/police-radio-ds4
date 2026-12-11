$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$csc=Join-Path $env:SystemRoot 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if(-not(Test-Path -LiteralPath $csc)){throw '.NET Framework C# compiler was not found.'}
$output=Join-Path $project 'build'
$null=New-Item -ItemType Directory -Path $output -Force
& $csc /nologo /target:winexe /platform:x64 /optimize+ /debug- /reference:System.Windows.Forms.dll /reference:System.Drawing.dll ('/win32manifest:'+(Join-Path $project 'setup\app.manifest')) ('/out:'+(Join-Path $output 'Setup.exe')) (Join-Path $project 'setup\InstallerEngine.cs') (Join-Path $project 'setup\Program.cs') (Join-Path $project 'setup\AssemblyInfo.cs')
if($LASTEXITCODE-ne0){throw 'Graphical setup compilation failed.'}
& $csc /nologo /target:exe /platform:x64 /optimize+ /debug- ('/out:'+(Join-Path $output 'Setup.Tests.exe')) (Join-Path $project 'setup\InstallerEngine.cs') (Join-Path $project 'tests\setup_tests.cs')
if($LASTEXITCODE-ne0){throw 'Graphical setup tests compilation failed.'}
