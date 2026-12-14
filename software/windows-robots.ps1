robot -d .\robots\logs -v SIM_EXE:.\src\rtt\project\build_pc_hcpu\main.exe .\robots\smoke_test.robot 2>&1 | Tee-Object -FilePath .\robots\logs\robot_console.txt

