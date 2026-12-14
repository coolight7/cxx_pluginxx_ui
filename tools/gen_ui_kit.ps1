# 生成扩展 kit 与客户端专属块表（调用方仓库只给定义文件、目录与命名空间）
#
# 用法（在调用方的仓库里调用，路径都传绝对路径；需要 Dart SDK）：
#   pwsh -NoProfile -File <本库>/tools/gen_ui_kit.ps1 `
#       -KitDef <扩展 kit 定义> -BlocksDef <客户端块定义> -Prefix <前缀> `
#       -Namespace <C++ kit 命名空间> -BlocksNamespace <C++ 块表命名空间> `
#       -SdkDir <C++ 头目录> -JsDir <JS 产物目录> -DocsDir <文档目录> `
#       [-Targets cpp,js] [-DartDir <Dart 产物目录>] [-FixtureDir <样例目录>] `
#       [-SourceNote '<生成物头部写的定义来源>']
#
# 说明：
# - 生成器是本库的 `tools/gen_ui.dart`：必须在库根目录下运行（它按相对路径读
#   `schema/ui.def.json`），所以这里自己切到库根目录；
# - 生成器只往一个 `--out` 目录里写，这里先落到临时目录，再按调用方给的目录摆放成
#   仓库里的文件名（文档名用连字符：`<前缀>-ui-kit.md` / `<前缀>-ui-blocks.md`）；
# - 只摆给了目录的产物：没给 `-DartDir` 就不摆 Dart 块表，没给 `-FixtureDir` 就不摆样例；
# - 产物是提交物：改定义文件后重跑并一起提交。
param(
    [string]$LibRoot = (Split-Path -Parent $PSScriptRoot),
    [Parameter(Mandatory = $true)][string]$KitDef,
    [Parameter(Mandatory = $true)][string]$BlocksDef,
    [Parameter(Mandatory = $true)][string]$Prefix,
    [Parameter(Mandatory = $true)][string]$Namespace,
    [Parameter(Mandatory = $true)][string]$BlocksNamespace,
    [Parameter(Mandatory = $true)][string]$SdkDir,
    [Parameter(Mandatory = $true)][string]$JsDir,
    [Parameter(Mandatory = $true)][string]$DocsDir,
    [string]$Targets = 'cpp,js',
    [string]$DartDir = '',
    [string]$FixtureDir = '',
    [string]$SourceNote = ''
)

$ErrorActionPreference = 'Stop'

$genScript = Join-Path $LibRoot 'tools/gen_ui.dart'
foreach ($p in @($LibRoot, $genScript, $KitDef, $BlocksDef)) {
    if (-not (Test-Path $p)) {
        throw "找不到 $p （子模块没初始化？跑一次 git submodule update --init --recursive）"
    }
}
if (-not (Get-Command dart -ErrorAction SilentlyContinue)) {
    throw 'PATH 里没有 dart（描述层库的生成器是 Dart 写的）'
}

# 生成到临时目录，再按调用方的目录结构摆放
$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("pluginxx-ui-kit-" + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $tmp | Out-Null
try {
    $genArgs = @(
        'run', 'tools/gen_ui.dart',
        '--ext-kit', $KitDef,
        '--ext-ui', $BlocksDef,
        '--prefix', $Prefix,
        '--namespace', $Namespace,
        '--blocks-namespace', $BlocksNamespace,
        '--targets', $Targets,
        '--out', $tmp
    )
    if ($SourceNote) {
        $genArgs += @('--source-note', $SourceNote)
    }
    Push-Location $LibRoot
    try {
        & dart @genArgs
        if ($LASTEXITCODE -ne 0) { throw "生成器退出码 $LASTEXITCODE" }
    } finally {
        Pop-Location
    }

    # 生成器按前缀起名：<前缀>_ui_kit.* / <前缀>_ui_blocks.*
    $copies = @(
        @{ From = "${Prefix}_ui_kit.g.h";    Dir = $SdkDir;  Name = "${Prefix}_ui_kit.g.h" }
        @{ From = "${Prefix}_ui_kit.js";     Dir = $JsDir;   Name = "${Prefix}_ui_kit.js" }
        @{ From = "${Prefix}_ui_kit.md";     Dir = $DocsDir; Name = "${Prefix}-ui-kit.md" }
        @{ From = "${Prefix}_ui_blocks.g.h"; Dir = $SdkDir;  Name = "${Prefix}_ui_blocks.g.h" }
        @{ From = "${Prefix}_ui_blocks.md";  Dir = $DocsDir; Name = "${Prefix}-ui-blocks.md" }
    )
    if ($DartDir) {
        $copies += @{
            From = "${Prefix}_ui_blocks.g.dart"
            Dir  = $DartDir
            Name = "${Prefix}_ui_blocks.g.dart"
        }
    }
    if ($FixtureDir) {
        $copies += @{
            From = "${Prefix}_ui_blocks.samples.json"
            Dir  = $FixtureDir
            Name = "${Prefix}_ui_blocks.samples.json"
        }
    }
    foreach ($c in $copies) {
        $src = Join-Path $tmp $c.From
        if (-not (Test-Path $src)) {
            throw "生成器没有产出 $($c.From)（-Targets 里是不是少了对应语言？）"
        }
        New-Item -ItemType Directory -Force -Path $c.Dir | Out-Null
        Copy-Item $src (Join-Path $c.Dir $c.Name) -Force
    }

    Write-Output '生成完成：'
    foreach ($c in $copies) {
        Write-Output ("  " + (Join-Path $c.Dir $c.Name))
    }
} finally {
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}
