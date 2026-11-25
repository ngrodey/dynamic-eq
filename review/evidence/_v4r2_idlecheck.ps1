# V4R2 idle gate (AC-VR2.1): no cl/MSBuild/link, CPU load low. Read-only checks.
$procs = Get-Process cl,MSBuild,link -ErrorAction SilentlyContinue
if ($procs) { "BUILD_PROCS: " + (($procs | ForEach-Object { "$($_.Name):$($_.Id)" }) -join ', ') } else { "BUILD_PROCS: none" }
$load = (Get-CimInstance Win32_Processor | Measure-Object -Property LoadPercentage -Average).Average
"CPU_LOAD_PCT: $load"
"TOP_CPU:"
Get-Process | Sort-Object CPU -Descending | Select-Object -First 5 Name,Id,CPU | Format-Table -AutoSize | Out-String
"IDLECHECK_DONE $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"
