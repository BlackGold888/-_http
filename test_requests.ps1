param([string]$BaseUrl = "http://localhost:8080")

$script:pass = 0
$script:fail = 0

function Invoke-Register {
    param($Body)
    $json = $Body | ConvertTo-Json -Compress -Depth 5
    try {
        $resp = Invoke-WebRequest -Uri "$BaseUrl/auth/register" -Method Post `
            -ContentType "application/json" -Body $json -UseBasicParsing
        return [pscustomobject]@{ Status = [int]$resp.StatusCode; Body = $resp.Content }
    } catch [System.Net.WebException] {
        $r = $_.Exception.Response
        if ($null -eq $r) { throw }
        $code = [int]$r.StatusCode
        $reader = New-Object System.IO.StreamReader($r.GetResponseStream())
        $content = $reader.ReadToEnd()
        $reader.Close()
        return [pscustomobject]@{ Status = $code; Body = $content }
    }
}

function Check {
    param([string]$Name, [int]$Expected, $Result)
    if ($Result.Status -eq $Expected) {
        Write-Host ("[PASS] {0} -> {1}" -f $Name, $Result.Status) -ForegroundColor Green
        $script:pass++
    } else {
        Write-Host ("[FAIL] {0} -> got {1}, expected {2}" -f $Name, $Result.Status, $Expected) -ForegroundColor Red
        Write-Host ("       {0}" -f $Result.Body)
        $script:fail++
    }
}

$u = "ivan_" + (Get-Random -Maximum 1000000)

Write-Host "== Testing $BaseUrl/auth/register ==`n"

$r1 = Invoke-Register @{ username = $u; email = "$u@example.com"; phone = "+79001234567"; password = "SecurePass1" }
Check "create individual" 200 $r1

$r2 = Invoke-Register @{ username = $u; email = "$u@example.com"; phone = "+79001234567"; password = "SecurePass1" }
Check "idempotent repeat" 200 $r2

$r3 = Invoke-Register @{ username = $u; email = "other_$u@example.com"; phone = "+79001234567"; password = "SecurePass1" }
Check "conflict (registration_failed)" 400 $r3

$b = "ooo_" + (Get-Random -Maximum 1000000)
$r4 = Invoke-Register @{ username = $b; email = "$b@stroy.ru"; phone = "+74951234567"; password = "CompanyPass1"; role = "business_account"; company_name = "OOO StroyMaterial"; inn = "7712345678" }
Check "business_account" 200 $r4

$r5 = Invoke-Register @{ username = ("nc_" + (Get-Random)); email = "nc@stroy.ru"; phone = "+74951234567"; password = "CompanyPass1"; role = "business_account" }
Check "business_account missing company_name" 400 $r5

$r6 = Invoke-Register @{ username = ("adm_" + (Get-Random)); email = "adm@example.com"; phone = "+700"; password = "SecurePass1"; role = "admin" }
Check "forbidden role (admin)" 403 $r6

$r7 = Invoke-Register @{ username = ""; email = "not-an-email"; phone = "+7900"; password = "short" }
Check "validation error" 400 $r7

Write-Host ("`n== {0} passed, {1} failed ==" -f $script:pass, $script:fail)
if ($script:fail -gt 0) { exit 1 }
