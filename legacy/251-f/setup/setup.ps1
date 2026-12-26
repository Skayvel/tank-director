# SPDX-License-Identifier: GPL-3.0-or-later
[CmdletBinding()]
param([ValidateSet('Check','Install','Restore')][string]$Action='Check',[string]$Root)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$homeDir=$PSScriptRoot
function Read-JsonFile([string]$Path) {
    [IO.File]::ReadAllText($Path,[Text.Encoding]::UTF8) | ConvertFrom-Json
}
function Get-Digest([string]$Path) {
    (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
}
function Assert-Idle {
    if (Get-Process -Name left4dead2,srcds,srcds_win64 -ErrorAction SilentlyContinue) {
        throw '请先退出游戏及专服，安装器不会关闭进程。'
    }
}
function Get-PlainPath([string]$Base,[string]$Key) {
    if ($Key -notmatch '^[\w.() +@-]+(/[\w.() +@-]+)*$' -or $Key -match '(^|/)\.\.?(/|$)') {
        throw "拒绝路径 $Key"
    }
    $path=$Base
    foreach ($part in $Key.Split('/')) {
        $path=[IO.Path]::Combine($path,$part)
        if (([IO.File]::Exists($path) -or [IO.Directory]::Exists($path)) -and
            ([IO.File]::GetAttributes($path) -band [IO.FileAttributes]::ReparsePoint)) {
            throw "拒绝重定向路径 $path"
        }
    }
    if ($listen -and [IO.File]::Exists($path) -and (Get-Item -LiteralPath $path -Force).LinkType) {throw "拒绝文件链接 $path"}
    $path
}
function Select-CopyRoot {
    $choice=(Read-Host '请输入已授权的独立副本根目录绝对路径').Trim('"')
    if ($choice -notmatch '^[a-z]:[\\/]') {throw '必须输入本地绝对路径。'}
    return $choice
}
function Test-X86([string]$Path) {
    if (![IO.File]::Exists($Path)) {throw "缺少 $Path ，请按使用说明安装官方 Windows 依赖。"}
    $reader=[IO.BinaryReader]::new([IO.File]::OpenRead($Path))
    try {
        if ($reader.ReadUInt16() -ne 0x5a4d) {throw "文件格式不符 $Path"}
        $reader.BaseStream.Position=60
        $reader.BaseStream.Position=$reader.ReadUInt32()
        if ($reader.ReadUInt32() -ne 0x4550 -or $reader.ReadUInt16() -ne 0x14c) {throw "需要 Windows x86 版本 $Path"}
    } finally {$reader.Dispose()}
}
function Test-ListenState([string]$Key) {
    $isSlot=$Key -cmatch "^$sm/data/tr251-listen\.(txt|bak)\z"
    if (!$isSlot -and $Key -cnotmatch "^$sm/configs/tankrun_control_(settings|originals|preset[1-8])\.cfg(\.bak|\.deleted)?\z") {return $false}
    if (!$isSlot) {$kind=$Matches[1]}
    $path=Get-PlainPath $Root $Key
    if (![IO.File]::Exists($path) -or [IO.FileInfo]::new($path).Length -gt 65536) {return $false}
    if ($Key.EndsWith('.bak')) {
        $primary=if ($isSlot) {"$sm/data/tr251-listen.txt"} else {$Key.Substring(0,$Key.Length-4)}
        if (![IO.File]::Exists((Get-PlainPath $Root $primary)) -and
            ($isSlot -or !$kind.StartsWith('preset') -or ![IO.File]::Exists((Get-PlainPath $Root "$primary.deleted")))) {return $false}
    }
    $body=[Text.UTF8Encoding]::new($false,$true).GetString([IO.File]::ReadAllBytes($path))
    if ($isSlot) {
        if ($body -cnotmatch '\ATR251 ([1-9]|[12][0-9]|3[0-2]) (0|[1-9]|[12][0-9]|3[01])(?:\r?\n)?\z') {return $false}
        return [int]$Matches[2] -lt [int]$Matches[1]
    }
    $preset=$kind.StartsWith('preset')
    if (!$preset -and $Key.EndsWith('.deleted')) {return $false}
    $lines=($body -replace '\r?\n\z','') -split '\r?\n'
    if ($lines.Count -lt 3 -or $lines.Count -ge 1024 -or $lines[0] -cne '#version=1' -or $lines[-1] -cne '#end') {return $false}
    $schema='{"tankrun_auto_spawn":[1,1,0.0,1.0],"tankrun_auto_interval":[1,0,0.5,600.0],"tankrun_auto_limit":[1,1,0.0,254.0],"tankrun_rotate_oldest":[1,1,0.0,1.0],"tankrun_fast_slot_reclaim":[1,1,0.0,2.0],"tankrun_auto_double":[1,1,0.0,1.0],"tankrun_auto_count":[1,1,1.0,2147483520.0],"tankrun_spawn_mode":[1,1,0.0,4.0],"tankrun_tank_health":[1,1,0.0,20000.0],"tankrun_tank_maxhealth":[1,1,0.0,20000.0],"tankrun_mode_health_sync":[1,1,0.0,1.0],"tankrun_tank_damage_scale":[1,0,0.1,10.0],"tankrun_fire_damage_scale":[1,0,0.0,10.0],"tankrun_speed_scale":[1,0,0.5,2.0],"tankrun_claw_damage_scale":[1,0,0.05,10.0],"tankrun_claw_block_hit":[1,1,0.0,1.0],"tank_swing_range":[0,0,16.0,500.0],"tank_attack_range":[0,0,0.0,500.0],"tank_fist_radius":[0,0,0.0,200.0],"tank_swing_interval":[0,0,0.1,10.0],"tank_swing_fast_interval":[0,0,0.1,10.0],"tank_swing_miss_interval":[0,0,0.1,10.0],"tank_windup_time":[0,0,0.0,5.0],"tank_swing_duration":[0,0,0.0,5.0],"z_tank_attack_interval":[0,0,0.1,10.0],"tankrun_rock_types":[1,1,0.0,15.0],"tankrun_rock_no_turn":[1,1,0.0,1.0],"tankrun_rock_keep_loft":[1,1,0.0,1.0],"tankrun_rock_after_delay":[1,0,0.0,1.5],"tankrun_rock_cancel_clear_stamina":[1,1,0.0,1.0],"tankrun_rock_recovery":[1,0,0.0,3.0],"tankrun_rock_enabled":[1,1,0.0,1.0],"tankrun_rock_min_delay":[1,0,0.0,60.0],"tankrun_rock_force_scale":[1,0,0.2,3.0],"z_tank_throw_interval":[0,0,0.0,999999.0],"tank_throw_min_interval":[0,0,0.0,120.0],"z_tank_throw_fail_interval":[0,0,0.0,120.0],"tank_throw_allow_range":[0,0,0.0,5000.0],"z_tank_throw_force":[0,0,0.0,3000.0],"tank_throw_lead_time_factor":[0,0,0.0,5.0],"tank_throw_loft_rate":[0,0,0.0,1.0],"tank_throw_max_loft_angle":[0,0,0.0,89.0],"tank_throw_aim_error":[0,0,0.0,500.0],"tank_rock_overhead_percent":[0,0,0.0,100.0],"tankrun_target_mode":[1,1,0.0,4.0],"tankrun_target_fixed":[1,1,0.0,255.0],"tankrun_target_skip_incap":[1,1,0.0,1.0],"tankrun_target_hysteresis":[1,0,0.0,2000.0],"tankrun_target_scan":[1,0,0.1,5.0],"tankrun_firstrock_enabled":[1,1,0.0,1.0],"tankrun_firstrock_allow_props":[1,1,0.0,1.0],"tankrun_firstrock_quick_throw":[1,1,0.0,1.0],"tankrun_firstrock_quick_range":[1,0,0.0,1000.0],"tankrun_firstrock_timeout":[1,0,0.0,30.0],"tankrun_firstrock_attempts":[1,1,1.0,5.0],"tankrun_ai_only":[1,1,0.0,1.0],"tankrun_spawn_visibility":[1,1,0.0,2.0],"tankrun_spawn_min_dist":[1,0,0.0,5000.0],"tankrun_spawn_max_dist":[1,0,100.0,10000.0],"tankrun_spawn_attempts":[1,1,1.0,20.0],"tankrun_spawn_fallback":[1,1,0.0,1.0],"tankrun_human_seats":[1,1,0.0,1.0],"tankrun_afk_timeout":[1,1,0.0,3600.0],"tankrun_skip_intro":[1,1,0.0,2.0],"tankrun_fast_wipe":[1,1,0.0,2.0],"tankrun_wipe_delay":[1,0,0.5,7.0],"tankrun_no_friendly_fire":[1,1,0.0,1.0],"tankrun_no_water_slowdown":[1,1,0.0,1.0],"tankrun_rock_target_glow":[1,1,0.0,1.0],"tankrun_deaths_door":[1,1,0.0,1.0],"tankrun_bait_rock_slay":[1,1,0.0,1.0],"tankrun_bait_punch_slay":[1,1,0.0,1.0],"z_spawn_range":[0,0,200.0,10000.0],"z_spawn_safety_range":[0,0,0.0,5000.0],"z_finale_spawn_tank_safety_range":[0,0,0.0,5000.0],"nb_allow_avoiding":[0,1,0.0,1.0],"nb_allow_climbing":[0,1,0.0,1.0],"tank_stuck_failsafe":[0,1,0.0,1.0],"tank_stuck_time_choose_new_target":[0,0,0.0,30.0],"tank_stuck_time_suicide":[0,0,0.0,60.0],"tank_visibility_tolerance_suicide":[0,0,0.0,120.0],"tankrun_rock_pairing":[1,1,0.0,1.0],"tankrun_rock_glow":[1,1,0.0,1.0],"tankrun_player_limit":[1,1,-1.0,31.0],"tankrun_capacity_enabled":[1,1,0.0,1.0],"tankrun_claw_types_idle":[1,1,0,7],"tankrun_claw_types_rock":[1,1,0,7],"tankrun_claw_range_idle":[1,0,0,500],"tankrun_claw_range_rock":[1,0,0,500],"tankrun_rock_view_undercut":[1,1,0,2],"tankrun_rock_view_onehand":[1,1,0,2],"tankrun_rock_view_hip":[1,1,0,2],"tankrun_rock_view_twohand":[1,1,0,2]}' | ConvertFrom-Json
    $seen=@{}
    foreach ($line in $lines[1..($lines.Count-2)]) {
        if ([Text.Encoding]::UTF8.GetByteCount($line) -gt 508) {return $false}
        if ($line -cmatch '^#name=([^\x00-\x1f\x7f]+)\z') {
            if (!$preset -or $seen.ContainsKey('#name') -or $Matches[1].Trim() -cne $Matches[1] -or [Text.Encoding]::UTF8.GetByteCount($Matches[1]) -ge 64) {return $false}
            $seen['#name']=1
            continue
        }
        if ($line -cnotmatch '^([a-z0-9_]+)=([+-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)\z') {return $false}
        $k=$Matches[1]
        $num=$Matches[2]
        $prop=$schema.PSObject.Properties[$k]
        if (!$prop -or $seen.ContainsKey($k)) {return $false}
        $rule=$prop.Value
        if ($kind -eq 'settings' -and !$rule[0]) {return $false}
        $value=[double]::Parse($num,[Globalization.NumberStyles]::Float,[Globalization.CultureInfo]::InvariantCulture)
        if ($value -lt $rule[2] -or $value -gt $rule[3] -or ($rule[1] -and [math]::Truncate($value) -ne $value)) {return $false}
        if ($k -eq 'tankrun_auto_interval' -and $value -le 0) {return $false}
        $seen[$k]=1
    }
    return !$preset -or ($seen.Count -gt 1 -and $seen.ContainsKey('#name'))
}
function Test-ListenDependencies {
    foreach ($file in @('bin/engine.dll','left4dead2/bin/server.dll','left4dead2/bin/client.dll',
        'left4dead2/addons/metamod/bin/server.dll','left4dead2/addons/metamod/bin/metamod.2.l4d2.dll',
        "$sm/bin/sourcemod_mm.dll","$sm/bin/sourcemod.logic.dll","$sm/bin/sourcemod.2.l4d2.dll",
        "$sm/bin/sourcepawn.jit.x86.dll","$sm/extensions/dhooks.ext.dll","$sm/extensions/bintools.ext.dll",
        "$sm/extensions/sdkhooks.ext.2.l4d2.dll","$sm/extensions/sdktools.ext.2.l4d2.dll")) {
        $full=Get-PlainPath $Root $file
        Test-X86 $full
        if ($file -like "$sm/bin/*" -and [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($full)).Contains('TR251_')) {
            throw '检测到专服定制 SourceMod。房主版仅支持标准运行时。'
        }
    }
    $loaders=@{'left4dead2/addons/metamod.vdf'='addons/metamod/bin/server'
               'left4dead2/addons/metamod/sourcemod.vdf'='addons/sourcemod/bin/sourcemod_mm'}
    foreach ($file in $loaders.Keys) {
        $full=Get-PlainPath $Root $file
        if (![IO.File]::Exists($full) -or ![IO.File]::ReadAllText($full).Replace('\','/').ToLowerInvariant().Contains($loaders[$file])) {
            throw "请核对官方标准 VDF 加载入口 $full"
        }
    }
    foreach ($file in 'left4dead2/addons/tr_slots251','left4dead2/cfg/tr_native.cfg','left4dead2/cfg/tr_native_lab.cfg') {
        if (Test-Path -LiteralPath (Get-PlainPath $Root $file)) {throw "专服文件冲突 $file"}
    }
    foreach ($dir in 'left4dead2/addons','left4dead2/addons/metamod',"$sm/plugins","$sm/extensions","$sm/gamedata/custom","$sm/gamedata","$sm/configs","$sm/data",'left4dead2/cfg','left4dead2/cfg/sourcemod') {
        $folder=Get-PlainPath $Root $dir
        if (![IO.Directory]::Exists($folder)) {continue}
        foreach ($entry in Get-ChildItem -LiteralPath $folder -Force) {
            $rel="$dir/$($entry.Name)"
            if ($files.ContainsKey($rel)) {continue}
            if ($rel -eq $tempKey -and (Test-GeneratedData (Get-PlainPath $Root $tempKey))) {continue}
            if ($entry.Name -match '^(l4dtoolz|left255dead|left4downtown|left4dhooks|tr_slots|tankdirector|tankrun|tr251|tr_native|lux_library|tickrate|nff)') {
                if (Test-ListenState $rel) {continue}
                throw "旧主件、配置、数据或扩展冲突 $rel 。请使用独立干净副本。"
            }
        }
    }
    $pendingDirs=[Collections.Generic.Stack[string]]::new()
    $pendingDirs.Push("$sm/plugins")
    while ($pendingDirs.Count) {
        $dir=$pendingDirs.Pop()
        $folder=Get-PlainPath $Root $dir
        if (![IO.Directory]::Exists($folder)) {continue}
        foreach ($entry in Get-ChildItem -LiteralPath $folder -Force) {
            $rel="$dir/$($entry.Name)"
            if ($entry.PSIsContainer) {
                if ($entry.Name -ne 'disabled') {$pendingDirs.Push($rel)}
            } elseif ($entry.Extension -eq '.smx' -and !$files.ContainsKey($rel)) {
                if ($entry.Name -match 'tankdirector|tankrun|tr251|left4dhooks|left4downtown' -or
                    (Get-Digest (Get-PlainPath $Root $rel)) -in @($files["$sm/plugins/tankdirector_menu.smx"],$files["$sm/plugins/left4dhooks.smx"],'efc5bd6e8311f7c36afea1dcefdbf74c7a445fd4cd74182b6a52653630547654')) {
                    throw "重复主件或依赖 $rel"
                }
            }
        }
    }
    foreach ($file in 'left4dead2/cfg/autoexec.cfg','left4dead2/cfg/listenserver.cfg','left4dead2/cfg/server.cfg') {
        $full=Get-PlainPath $Root $file
        if ([IO.File]::Exists($full) -and [IO.File]::ReadAllText($full) -match '(?im)^\s*(?:sm_cvar\s+)?(?:tankrun_|tr251_|exec\s+["'']?tr_native)') {throw "发现旧启动设置 $file"}
    }
}
function Assert-Layout {
    $valve='c1007187e05ed681173b1c44c043980edf72dfcb2183ad90ec8e6d874d1b14e3'
    $stub=Get-PlainPath $Root 'left4dead2.exe'
    if (![IO.File]::Exists((Get-PlainPath $Root 'left4dead2/gameinfo.txt'))) {throw '缺少 gameinfo.txt。'}
    if ($listen) {
        foreach ($foreign in 'srcds.exe','bin/dedicated.dll','left4dead2/addons/tr_slots251') {
            if (Test-Path -LiteralPath (Get-PlainPath $Root $foreign)) {throw "混合安装，房主副本含专服标志 $foreign"}
        }
        if ((Get-Digest $stub) -eq $valve) {throw '该入口属于 222860 专服，请选真实客户端副本。'}
        return
    }
    # A stock SteamCMD install contains both EXEs. These extra files
    # supplement, never replace, the launcher's fixed seven-file checks.
    foreach ($pair in @(
        @('left4dead2.exe',$valve),
        @('left4dead2/bin/client.dll','4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d')
    )) {
        $p=Get-PlainPath $Root $pair[0]
        if ((Test-Path -LiteralPath $p) -and (![IO.File]::Exists($p) -or (Get-Digest $p) -ne $pair[1])) {
            throw "客户端或混合版本，非 222860 Build 26770943 原装文件 $($pair[0])"
        }
    }
    foreach ($pair in @(
        @('TankRun.py','3454da8c119ba1aec0445480a80ff962118529d5bd8d2e9de3248b3a9ca26db7'),
        @('runtime.json','804fedb4457581d28b48d05e7032f15e231c69761e17400916c0664a4c05b64e'),
        @('native_check.py','c5cb1d3cf58616738e3b344e9142f45924faecd2bb3466be5bb8075548508809')
    )) {
        if ((Get-Digest (Get-PlainPath $homeDir $pair[0])) -ne $pair[1]) {throw "预检文件不匹配 $($pair[0])"}
    }
}
function Test-GeneratedData([string]$Path) {
    # Left4DHooks 1.175 emits four variable addresses in an otherwise
    # fixed Windows file. Compare all other bytes with both item 258 runs.
    if (![IO.File]::Exists($Path) -or [IO.FileInfo]::new($Path).Length -ne 3598) {return $false}
    $bytes=[IO.File]::ReadAllBytes($Path)
    $encoding=[Text.Encoding]::GetEncoding(28591)
    $pattern='(?<=\\x68)(?:\\x[A-F0-9]{2}){4}(?=(?:\\x68)?")'
    $text=$encoding.GetString($bytes)
    if ([regex]::Matches($text,$pattern).Count -ne 4) {return $false}
    $normalized=[regex]::Replace($text,$pattern,('@'*16))
    $hash=[Security.Cryptography.SHA256]::Create()
    try {
        $digest=[BitConverter]::ToString($hash.ComputeHash($encoding.GetBytes($normalized))).Replace('-','')
        return $digest -eq '74e97cf9643d5db4f111d0250bbb8aa5255accba7e4db223e46ed4ecf3d34b7b'
    } finally {$hash.Dispose()}
}
function Show-Guide {
    if ($listen) {Write-Host '本地真人房主仅用游戏聊天 !tank 或 !tank3，输入 !tank_help 查看指引。控制台和 RCON 不可代替房主。'}
    else {Write-Host '今后请用本包 TankRun.py 先干跑，正常退出在专服控制台用 quit。'}
}
function Update-Listen {
    $backup=Get-PlainPath $snapshot 'listen-r2.smx'
    if (Test-Path -LiteralPath $backup) {return}
    $dest=Get-PlainPath $Root $mainKey
    $stage=Join-Path $snapshot ([Guid]::NewGuid().ToString('N')+'.upgrade')
    [IO.File]::Copy((Get-PlainPath $homeDir "payload/$mainKey"),$stage)
    Assert-Idle
    if ((Get-Digest $stage) -ne $files[$mainKey] -or (Get-Digest $dest) -ne $oldSmx) {throw '主件发生变化，停止升级。'}
    [IO.File]::Replace($stage,$dest,$backup)
    Write-Host '已升级主件。首次还原退回旧版，再次还原卸载。'
}
function Restore-ListenUpgrade {
    $backup=Get-PlainPath $snapshot 'listen-r2.smx'
    $dest=Get-PlainPath $Root $mainKey
    if ((Get-Digest $backup) -ne $oldSmx -or (Get-Digest $dest) -ne $files[$mainKey]) {throw '主件或备份已改，保留现场。'}
    [IO.File]::Replace($backup,$dest,(Join-Path $snapshot ([Guid]::NewGuid().ToString('N')+'.r3')))
    Write-Host '已退回旧主件，仍为已安装。再次还原才卸载。'
}
function Save-GeneratedData([string]$Dir) {
    foreach ($part in 'configs','data') {
        $folder=Get-PlainPath $Root "$sm/$part"
        if (![IO.Directory]::Exists($folder)) {continue}
        foreach ($item in Get-ChildItem -LiteralPath $folder -File -Force) {
            if ($item.Name -notmatch '^(tankrun_control_|tr251-(slots|listen)\.)') {continue}
            $key="$sm/$part/$($item.Name)"
            $source=Get-PlainPath $Root $key
            $saved=Get-PlainPath $Dir "prior/$part/$($item.Name)"
            if (![IO.File]::Exists($saved)) {
                [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($saved))
                [IO.File]::Copy($source,$saved)
                if ((Get-Digest $source) -ne (Get-Digest $saved)) {throw '备份校验失败。'}
            }
        }
    }
    $file=Get-PlainPath $Root $tempKey
    if (![IO.File]::Exists($file)) {return}
    if (!(Test-GeneratedData $file)) {throw "保留未知内容，无法复用 $tempKey"}
    $saved=Get-PlainPath $Dir 'before/left4dhooks.temp.txt'
    if (![IO.File]::Exists($saved)) {
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($saved))
        [IO.File]::Copy($file,$saved)
        if ((Get-Digest $saved) -ne (Get-Digest $file)) {throw '无法完整备份运行数据。'}
    }
}
function Restore-Previous([string]$Dir) {
    if (!$listen) {
        $saved=Get-PlainPath $Dir 'valve-readme.txt'
        if ([IO.File]::Exists($saved)) {
            if ((Get-Digest $saved) -ne $readmeHash) {throw "原装说明备份不匹配 $saved"}
            $dest=Get-PlainPath $Root $stockKey
            if (Test-Path -LiteralPath $dest) {Write-Warning "保留现有说明，原件位于 $saved"}
            else {[IO.File]::Move($saved,$dest)}
        }
    }
    $saved=Get-PlainPath $Dir 'before/left4dhooks.temp.txt'
    if (![IO.File]::Exists($saved)) {return}
    if (!(Test-GeneratedData $saved)) {throw "运行数据备份不匹配 $saved"}
    $dest=Get-PlainPath $Root $tempKey
    if (![IO.File]::Exists($dest)) {[IO.File]::Copy($saved,$dest);return}
    if ((Get-Digest $dest) -eq (Get-Digest $saved)) {return}
    if (!(Test-GeneratedData $dest)) {Write-Warning "保留人工修改，原件位于 $saved";return}
    $id=[Guid]::NewGuid().ToString('N')
    [IO.File]::Copy($saved,"$Dir\$id.new")
    [IO.File]::Replace("$Dir\$id.new",$dest,"$Dir\$id.generated")
}
function Test-NativeProfile([bool]$Clean) {
    $py=Get-Command python.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (!$py -or $py.Source -match 'WindowsApps') {throw '专服需要 Python 3.11 或更高版本。'}
    $result=& $py.Source -I -B "$homeDir\native_check.py" $Root $Clean.ToString()
    if ($LASTEXITCODE) {
        if ("$result" -match '^ERR64 ([A-Za-z0-9+/=]+)$') {throw ([Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($Matches[1])))}
        throw '专服预检拒绝。请核对版本、插件、管理员文件与配置。'
    }
    Write-Host "$result"
}
function Undo-Copy($Record) {
    foreach ($key in @($Record.owned | Sort-Object -Descending)) {
        if (!$files.ContainsKey($key)) {throw "未知清单项 $key"}
        $dest=Get-PlainPath $Root $key
        if ([IO.File]::Exists($dest)) {
            $expected=if ($legacy -and $key -eq $mainKey) {$oldSmx} else {$files[$key]}
            if ((Get-Digest $dest) -eq $expected) {[IO.File]::Delete($dest)}
            else {Write-Warning "保留人工修改 $dest"}
        }
    }
}
function Invoke-Setup {
    Assert-Idle
    if ($Action -eq 'Restore') {
        if (!$installed) {throw '没有本包安装记录，未改动。'}
        if ($legacy -and (Test-Path -LiteralPath (Get-PlainPath $snapshot 'listen-r2.smx'))) {
            Restore-ListenUpgrade
            return
        }
        Undo-Copy $record
        Restore-Previous $snapshot
        [IO.File]::Move($state,"$snapshot\restored.json")
        Write-Host '已还原本次新增文件。保留手改内容、原有依赖、备份和运行时产生的数据。'
        return
    }
    if ($installed -and !$record.complete) {throw '上次安装未完成，请先双击还原。'}
    if ($listen) {Test-ListenDependencies} else {Test-NativeProfile (!$installed)}
    $newKeys=@()
    $kept=@()
    foreach ($key in ($files.Keys | Sort-Object)) {
        $dest=Get-PlainPath $Root $key
        if ([IO.File]::Exists($dest)) {
            if ($legacy -and $key -eq $mainKey) {
                $previous=Get-PlainPath $snapshot 'listen-r2.smx'
                if (!(Test-Path -LiteralPath $previous) -and (Get-Digest $dest) -eq $oldSmx) {continue}
                if (!(Test-Path -LiteralPath $previous) -or (Get-Digest $previous) -ne $oldSmx) {throw '旧件或备份不匹配，保留现场。'}
            }
            if ((Get-Digest $dest) -ne $files[$key]) {
                if ($installed -and $key -match '/configs/admins_simple.ini$') {continue}
                throw "目标文件不同，保留已有版本并停止 $key"
            }
            if (!$installed -and $key -notmatch '/(left4dhooks[^/]*|lux_library\.txt)$') {throw "已有非托管主件或数据 $key"}
            $kept+=$key
        } elseif ($installed) {throw "安装缺件 $key"} else {$newKeys+=$key}
    }
    if ($installed) {
        if ($Action -eq 'Install') {
            Save-GeneratedData $snapshot
            if ($legacy) {Update-Listen}
            Show-Guide
        } elseif ($legacy -and !(Test-Path -LiteralPath (Get-PlainPath $snapshot 'listen-r2.smx'))) {
            Write-Host '旧版主件可升级，请执行一键安装。'
        }
        Write-Host '已安装，校验通过。未重写配置。'
        return
    }
    if ($Action -eq 'Check') {Write-Host '安装前检查通过，未写入。';return}
    # Commit the main plugin only after its dependencies and game data are present.
    $newKeys=@($newKeys | Sort-Object { $_ -like '*/plugins/tankdirector_menu.smx' },{$_})
    $id=[Guid]::NewGuid().ToString('N')
    $snapshot=Get-PlainPath $Root ".tankrun-251f/$id"
    [void][IO.Directory]::CreateDirectory($snapshot)
    Save-GeneratedData $snapshot
    foreach ($key in $kept) {
        $to="$snapshot\before\$key"
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
        [IO.File]::Copy((Get-PlainPath $Root $key),$to)
    }
    $record=[ordered]@{revision=3;id=$id;package=$packageHash;owned=@($newKeys);shared=@($kept);complete=$false}
    $pending=$record | ConvertTo-Json -Depth 5
    [IO.File]::WriteAllText("$snapshot\before.json",$pending)
    [IO.File]::Copy("$homeDir\package.json","$snapshot\package.json")
    foreach ($key in $newKeys) {
        $temp="$snapshot\stage\$key"
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($temp))
        [IO.File]::Copy("$homeDir\payload\$key",$temp)
        if ((Get-Digest $temp) -ne $files[$key]) {throw "暂存校验失败 $key"}
    }
    Assert-Idle
    [IO.File]::Copy("$snapshot\before.json",$state)
    $added=[Collections.Generic.List[string]]::new()
    try {
        if (!$listen) {
            $stock=Get-PlainPath $Root $stockKey
            if ([IO.File]::Exists($stock)) {
                if ((Get-Digest $stock) -ne $readmeHash) {throw '原说明文件已改变。'}
                [IO.File]::Move($stock,"$snapshot\valve-readme.txt")
                Test-NativeProfile $true
            }
        }
        foreach ($key in $newKeys) {
            $dest=Get-PlainPath $Root $key
            [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))
            [IO.File]::Move("$snapshot\stage\$key",$dest)
            $added.Add($key)
        }
        Assert-Idle
        if (!$listen) {Test-NativeProfile $false}
        foreach ($key in $files.Keys) {
            if ((Get-Digest (Get-PlainPath $Root $key)) -ne $files[$key]) {throw "落盘校验失败 $key"}
        }
        $record.complete=$true
        [IO.File]::WriteAllText("$snapshot\done.json",($record | ConvertTo-Json -Depth 5))
        [IO.File]::Replace("$snapshot\done.json",$state,"$snapshot\pending.json")
    } catch {
        Undo-Copy @{owned=$added.ToArray()}
        Restore-Previous $snapshot
        [IO.File]::Move($state,"$snapshot\rolled-back.json")
        throw
    }
    Show-Guide
    Write-Host "安装成功，新增 $($newKeys.Count) 项，复用 $($kept.Count) 项。备份 $snapshot"
}
try {
    if ([Console]::IsOutputRedirected) {[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false)}
    $listen=$false
    $package=Read-JsonFile "$homeDir\package.json"
    $packageHash=Get-Digest "$homeDir\package.json"
    if ($package.target -notin 'Listen','Native' -or $package.version -ne '251-f') {throw '包类型错误。'}
    $listen=$package.target -eq 'Listen'
    $sm='left4dead2/addons/sourcemod'
    $exe=if ($listen) {'left4dead2.exe'} else {'srcds.exe'}
    $oldPackage='6f279e197379cc19e6383266259248f5baf08b2218aaa1b73ee3cc1247131c72'
    $oldSmx='7d89aa39b1e56f03e4d7f3da8355b8de62383219bc3a7bce6ec540769a8fdf1a'
    $mainKey="$sm/plugins/tankdirector_menu.smx"
    $legacy=$false
    $pin=if ($listen) {'0000000000000000000000000000000000000000000000000000000000000000'} else {'0e645f5c1ce442004a9be4490efc9e1429f553beccd088468d11b6415db21425'}
    if ($pin -ne $packageHash) {throw '251-f 安装清单不匹配。'}
    $stockKey='left4dead2/addons/readme.txt'
    $readmeHash='106a2f5dd1785e3c1b78abbd8f6433c8e787f8bdb07445e3072f73a597d1ea06'
    $tempKey="$sm/gamedata/left4dhooks.temp.txt"
    Write-Host "Tank Run 251-f Setup-r3.1  $($package.target)  $Action"
    $interactive=!$Root
    if ($interactive) {$Root=Select-CopyRoot}
    if ($Root -notmatch '^[a-z]:[\\/]' -or $Root -match '(^|[\\/])\.\.([\\/]|$)') {throw '请输入本地绝对路径。'}
    $Root=[IO.Path]::GetFullPath($Root).TrimEnd('\')
    if ($Root -notmatch '^[a-z]:\\.+') {throw '请选择本地独立目录。'}
    for ($dir=[IO.DirectoryInfo]::new($Root);$dir;$dir=$dir.Parent) {
        if (!$dir.Exists -or ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint)) {throw "拒绝目录 $dir"}
    }
    Test-X86 (Get-PlainPath $Root $exe)
    Assert-Layout
    $files=@{}
    foreach ($prop in $package.files.PSObject.Properties) {
        $key=$prop.Name
        if ($key -notmatch '^left4dead2/(addons|cfg)/' -or $prop.Value -notmatch '^[a-f0-9]{64}$' -or
            ($listen -and (!$key.StartsWith("$sm/") -or $key -notmatch '\.(smx|cfg|txt)$'))) {throw "清单无效 $key"}
        if ((Get-Digest (Get-PlainPath $homeDir "payload/$key")) -ne $prop.Value) {throw "安装包不完整 $key"}
        $files.Add($key,$prop.Value)
    }
    $state=Get-PlainPath $Root '.tankrun-251f/active.json'
    $installed=[IO.File]::Exists($state)
    if ($installed) {
        $record=Read-JsonFile $state
        $legacy=$listen -and $record.package -eq $oldPackage
        if ((!$legacy -and $record.package -ne $packageHash) -or $record.id -notmatch '^[a-f0-9]{32}$') {throw '请用原安装包还原。'}
        $snapshot=Get-PlainPath $Root ".tankrun-251f/$($record.id)"
        if ($legacy -and $mainKey -notin @($record.owned)) {throw '旧版主件无所有权记录。'}
        if ((Get-Digest (Get-PlainPath $snapshot 'package.json')) -ne $record.package) {throw '原备份不匹配。'}
    }
    if ($interactive -and $Action -ne 'Check' -and (Read-Host "确认 $Root 为可修改的独立副本？输入 Y") -ne 'Y') {throw '已取消。'}
    $mutex=[Threading.Mutex]::new($false,("Local\TankRun251fSetup-" + $package.target))
    try {
        if (!$mutex.WaitOne(0)) {throw '另一个安装器正在操作。'}
        try {Invoke-Setup} finally {$mutex.ReleaseMutex()}
    } finally {$mutex.Dispose()}
} catch {Write-Host $_.Exception.Message -ForegroundColor Red; exit 1}
