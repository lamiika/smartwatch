winget install --id Git.Git -e --source winget
winget install --id astral-sh.uv -e --source winget
winget install -e --id Python.Python.3.12 --source winget
winget install --id Microsoft.VisualStudio.2022.Community --override "--quiet --wait --add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended" --source winget

