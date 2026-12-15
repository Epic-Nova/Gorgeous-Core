#requires -Version 7.0

<#
.SYNOPSIS
Generates IDE files for one Unreal project and times the UBT invocation.
.DESCRIPTION
The default includes only the host platform and keeps IntelliSense data.
Use -Minimal for a quick refresh without IntelliSense or Shipping/Test
configurations. Use -Full to restore the usual platform and configuration
selection for this game. These switches only affect generated IDE files.
.PARAMETER EngineRoot
Unreal installation or source root containing the Engine directory.
.PARAMETER ProjectFile
Path to the project's .uproject file.
.EXAMPLE
pwsh -File Tools/GenerateGorgeousProjectFiles.ps1 -EngineRoot 'C:\UE_5.8' -ProjectFile 'D:\Games\Demo\Demo.uproject' -Minimal
.LINK
https://dev.epicgames.com/documentation/en-us/unreal-engine/how-to-generate-unreal-engine-project-files-for-your-ide?application_version=5.8
#>
[CmdletBinding(DefaultParameterSetName = 'CurrentPlatform')]
param(
    [Parameter(Mandatory)] [string]$EngineRoot,
    [Parameter(Mandatory)] [string]$ProjectFile,
    [Parameter(ParameterSetName = 'Minimal')] [switch]$Minimal,
    [Parameter(ParameterSetName = 'Full')] [switch]$Full
)

$ErrorActionPreference = 'Stop'
$Project = Get-Item -LiteralPath $ProjectFile
if ($Project -isnot [IO.FileInfo] -or $Project.Extension -ne '.uproject') {
    throw "Expected a .uproject file at '$ProjectFile'."
}

# Engine wrappers select the bundled .NET SDK and the matching UBT.
$Wrapper = if ($IsWindows) { 'Build.bat' } elseif ($IsMacOS) { 'Mac/Build.sh' } else { 'Linux/Build.sh' }
$Launcher = Join-Path $EngineRoot "Engine/Build/BatchFiles/$Wrapper"
if (-not (Test-Path -LiteralPath $Launcher -PathType Leaf)) {
    throw "Unreal build wrapper not found at '$Launcher'. Pass the directory containing Engine."
}
$Launcher = (Get-Item -LiteralPath $Launcher).FullName
if ($IsWindows -and ($Launcher + $Project.FullName) -match '[&|<>^%!]') {
    throw 'The Windows batch wrapper requires paths without cmd.exe metacharacters.'
}

$UbtArguments = @('-ProjectFiles', "-Project=$($Project.FullName)", '-Game')
if (-not $Full) { $UbtArguments += '-CurrentPlatform' }
if ($Minimal) { $UbtArguments += '-NoIntelliSense', '-NoShippingConfigs' }

# Preserve UBT's exit code even if the caller enables native error promotion.
$PSNativeCommandUseErrorActionPreference = $false
$Timer = [Diagnostics.Stopwatch]::StartNew()
& $Launcher @UbtArguments
$Result = $LASTEXITCODE
$Timer.Stop()
Write-Host ('Project generation ({0}) took {1:N2}s, exit code {2}.' -f $PSCmdlet.ParameterSetName, $Timer.Elapsed.TotalSeconds, $Result)
exit $Result
