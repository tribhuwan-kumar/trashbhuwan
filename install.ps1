Write-Host "Installing trashbhuwan..."

try {
    # Detect CPU architecture
    $arch = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture
    if (-not $arch) {
        $arch = $env:PROCESSOR_ARCHITECTURE
    }

    switch -Regex ($arch.ToString()) {
        "^(X64|AMD64)$" {
            $assetName = "trashbhuwan-windows-x86_64.zip"
        }
        "ARM" {
            Write-Host "Windows ARM ($arch) is not supported yet. Skipping installation." -ForegroundColor Yellow
            exit 0
        }
        default {
            throw "Unsupported architecture: $arch"
        }
    }

    # Direct download URL for the latest release asset (avoids GitHub API rate limits)
    $repo = "tribhuwan-kumar/trashbhuwan"
    $url = "https://github.com"
    $url = (@("https:/", "github.com", $repo, "releases", "latest", "download", $assetName) -join "/")

    $installDir = "$env:USERPROFILE\.trashbhuwan"
    $tempZip = "$env:TEMP\$assetName"

    # Remove already existed
    Remove-Item $tempZip -Force -ErrorAction SilentlyContinue | Out-Null
    Remove-Item "$installDir/trashbhuwan" -Recurse -Force -ErrorAction SilentlyContinue | Out-Null

    # Download and extract
    Write-Host "Downloading latest version from $url..."
    $ProgressPreference = 'SilentlyContinue'
    Invoke-WebRequest -Uri $url -OutFile $tempZip -UseBasicParsing

    # Create install directory if it doesn't exist
    if (!(Test-Path $installDir)) {
        New-Item -ItemType Directory -Path $installDir | Out-Null
    }

    Expand-Archive -Path $tempZip -DestinationPath $installDir -Force

    # Add to PATH if not already there
    $currentPath = [Environment]::GetEnvironmentVariable("Path", "User")
    if ($currentPath -notlike "*$installDir*") {
        $newPath = if ($currentPath) { "$currentPath;$installDir" } else { $installDir }
        [Environment]::SetEnvironmentVariable("Path", $newPath, "User")
        $env:Path = [Environment]::GetEnvironmentVariable("Path", "User")
    }

    # Verify installation
    $binPath = Join-Path $installDir "trashbhuwan.exe"
    if (!(Test-Path $binPath)) {
        throw "trashbhuwan.exe not found in $binPath after installation"
    }

    # Cleanup
    Remove-Item $tempZip -Force
    Write-Host "trashbhuwan installed successfully, restart the terminal and run command 'trashbhuwan'" -ForegroundColor Green
} catch {
    Write-Host "Installation failed: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

