# SPDX-License-Identifier: MPL-2.0
param([string]$Version='0.28.0')
$ErrorActionPreference='Stop'
if($Version -notmatch '^\d+\.\d+\.\d+$'){throw 'Expected a numeric major.minor.patch version'}
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$source=(Resolve-Path -LiteralPath (Join-Path $root 'Builds\Windows')).Path
$target=Join-Path $root ("Builds\Origin-"+$Version+"-Win64.zip")
if(Test-Path -LiteralPath $target){throw "Archive already exists. Choose another version or move the previous archive. $target"}
$pref="Origin-$Version/"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$stage=$target+'.'+[Guid]::NewGuid().ToString('N')+'.partial'
$zip=[IO.Compression.ZipFile]::Open($stage,[IO.Compression.ZipArchiveMode]::Create)
try {
    $include='Engine\Binaries','Engine\Config','Engine\Content','Engine\Extras','Engine\Plugins','Origin\Binaries','Origin\Content','Origin.exe','承重练习场.cmd','滚木练习场.cmd','生产练习场.cmd','运输练习场.cmd','工坊练习场.cmd'
    foreach($relative in $include){
        foreach($item in Get-ChildItem -File -Recurse -LiteralPath (Join-Path $source $relative)){
            if($item.Extension -eq '.pdb'){continue}
            $entry=$item.FullName.Substring($source.Length+1).Replace('\','/')
            if($entry -match '(?i)(^|/)(Saved|Tests|Logs|Worlds)(/|$)'){throw "Unexpected user data $entry"}
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$item.FullName,($pref+$entry),[IO.Compression.CompressionLevel]::Fastest)
        }
    }
    $info=$zip.CreateEntry($pref+'试玩说明.txt')
    $text=[IO.StreamWriter]::new($info.Open(),[Text.UTF8Encoding]::new($true))
    try{
        $text.WriteLine("起源  $Version   Windows 键鼠试玩版")
        $text.WriteLine('完整解压到可写目录，双击最外层的 Origin.exe。首次启动可能需要等待片刻。')
        $text.WriteLine('双击「工坊练习场.cmd」，按 L 打开工位。每张空台点一次「压一块坯」。晾干后选择带窑号和燃料的按钮，冷却后点「装车」。更多操作里可分步制作，T 备料，F 压坯，Enter 只送窑。Esc 返回，朝右侧的车空手按 E 推走，X 停车。')
        $text.WriteLine('正常世界按 J 选择建造，再按 J 搭工作桌，再备 8 根木条，空手对准平地按 Shift + J 搭制坯台。土窑自己用 K 垒。')
        $text.WriteLine('双击「运输练习场.cmd」，按 4 拿箱，X 放下，F 存取。可选一件或整组，Shift + 单击也能转移整组。双手占用可选「收好再推车」。V 用 6 根木条装轮架。空手 E 搬箱或推车，X 放下。')
        $text.WriteLine('双击「生产练习场.cmd」，按 V 用两根木条给晾板搭雨棚。朝左边的窑按 T 装干坯，按 Shift + F 用木炭烧砖，冷却后按 G 取出。')
        $text.WriteLine('按住 Tab 看天气与加工进度。地上的原木遇雨会受潮，晴天或起风会干。烧砖按 F 用原木，Shift + F 用木炭。')
        $text.WriteLine('双击「滚木练习场.cmd」，按 X 放下原木，等它撞到坡下另一根木头，再按 Shift + X 放下板材。停稳后走近，空手 Q 或 E 捡起。')
        $text.WriteLine('想先试承重，可双击「承重练习场.cmd」。练习场不读写正式世界，退出后重置。点长板两端移动试重，连按两次 Esc 到桥边。')
        $text.WriteLine('WASD 行走，按住 Tab 看提示与方向，松开隐藏。左键挥斧，砍倒后可用斧头劈短。')
        $text.WriteLine('Q 左手拾取，E 右手拾取或收好物品。短按 F 使用，长按 F 查看操作。B 打开背包，点「工具」可以试转电机。')
        $text.WriteLine('C 打开木工设计，填长宽厚直接做板材，或先选基准面画草图。取料页点「精确定位」改坐标。选中背包内的成品木件可按 F 装配，点「精调」改尺寸。')
        $text.WriteLine('自由装配里点「承重测试」，点木件加试重，Shift 加滚轮调重量。按 F 回场景，滚轮旋转，按住左键放下。')
        $text.WriteLine('普通装配能叠放。空格跳跃，落地冲击可能压断薄板。Tab 检查，Shift + G 拆除。散落的整件和断木都要自己捡。')
        $text.WriteLine('5 拿铲子，右键采红土，左键回填。双手空着时按 K 垒泥，按住左键沿相邻格铺一层，Shift + 右键敲掉瞄准层。按 Esc 退出后捡散泥。')
        $text.WriteLine('Esc 逐层返回，在场景打开菜单。点「设置」改分辨率、鼠标速度或林地预载。林地预载默认自动，低占用会简化枝叶和远处阴影。内存告急时临时缩到 16 米。')
        $text.WriteLine('游戏约每 90 秒自动保存。退出后请备份整个 Origin\Saved\Worlds\Main 文件夹，包含 Regions 子目录。模板另存于 Origin\Saved\WoodTemplates。')
        $text.WriteLine('本压缩包不含个人存档或配置。解压到新目录会开始一个独立世界。')
    }finally{$text.Dispose()}
}finally{$zip.Dispose()}
$check=[IO.Compression.ZipFile]::OpenRead($stage)
try{
    foreach($key in '承重练习场.cmd','滚木练习场.cmd','生产练习场.cmd','运输练习场.cmd','工坊练习场.cmd','Origin.exe','Origin/Binaries/Win64/Origin.exe','Origin/Content/Paks/Origin-Windows.ucas','Origin/Content/Paks/Origin-Windows.utoc','Origin/Content/Paks/Origin-Windows.pak','Origin/Content/MotorExample/motor.csv'){
        if(!$check.GetEntry($pref+$key)){throw "Missing $key"}
    }
    "Runtime package contains $($check.Entries.Count) entries"
}finally{$check.Dispose()}
Move-Item -LiteralPath $stage -Destination $target
Get-Item -LiteralPath $target | Select-Object FullName,Length
