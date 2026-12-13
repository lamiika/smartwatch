if (-not (Test-Path ".\venv\Scripts\Activate.ps1")) {
    python -m venv venv
}
powershell.exe -Command "& '.\.venv\Scripts\Activate.ps1'; pip install robotframework robotframework-seriallibrary pyserial"
