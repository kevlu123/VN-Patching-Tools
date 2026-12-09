$ErrorActionPreference = "Stop"

$this_dir = $PSScriptRoot
$build_dir = "$this_dir/build"
$dist_dir = "$build_dir/dist"

# Ensure MSVC developer environment is sourced
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    Write-Error "Ensure you are in a MSVC developer environment"
    exit 1
}

# Build
cmake -S $this_dir -B $build_dir -G Ninja
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build $build_dir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# Package
mkdir $dist_dir -Force > $null
cp "$build_dir/willplus_utf8_launcher/willplus_utf8_launcher.exe" $dist_dir
cp "$build_dir/willplus_utf8_launcher_dll/willplus_utf8_launcher.dll" $dist_dir
cp "$build_dir/willplus_utf8_launcher_dll/willplus_utf8_launcher.pdb" $dist_dir

# Optionally copy to a destination folder if specified
if ($args.Count -eq 1) {
    cp -Path "$dist_dir/*" -Destination $args[0] -Recurse -Force
    exit 0
}
