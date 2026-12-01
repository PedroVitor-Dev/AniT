param(
    [Parameter(Mandatory)][string]$BuildDir,
    [Parameter(Mandatory)][string]$SdkDir,
    [Parameter(Mandatory)][string]$UiCheckout,
    [Parameter(Mandatory)][string]$H264Checkout,
    [Parameter(Mandatory)][string]$MiniMp4Checkout,
    [Parameter(Mandatory)][string]$Pkgconf,
    [Parameter(Mandatory)][string]$NativeTool,
    [Parameter(Mandatory)][string]$RuntimeBuilder,
    [string]$Assets = (Join-Path $PSScriptRoot '../../../assets'),
    [string]$Compiler = 'C:/Program Files/Windhawk/Compiler/bin'
)
$ErrorActionPreference = 'Stop'
$base = [IO.Directory]::CreateDirectory($BuildDir).FullName.Replace('\','/')
$src = $PSScriptRoot.Replace('\','/')
$native = "$UiCheckout/tooling/native"
$sdk = $SdkDir.Replace('\','/')
$clang = "$compiler/clang-20.exe"
$clangxx = "$compiler/clang++.exe"
$target = @('-target','x86_64-sie-ps5','-isysroot',$sdk,'-isystem',"$sdk/target/include/c++/v1",
  '-isystem',"$sdk/target/include",'-fvisibility-nodllstorageclass=default',
  '-fno-stack-protector','-fno-plt','-femulated-tls','-O2','-ffunction-sections','-fdata-sections')
function Check { if ($LASTEXITCODE -ne 0) { throw "Build command failed ($LASTEXITCODE)" } }

$env:Path = "$compiler/../x86_64-w64-mingw32/bin;$compiler;$env:Path"
& $RuntimeBuilder "$native/runtime/api-surface.txt" "$native/runtime/imports.txt" "$base/libc.elf"
Check
if ((Get-FileHash "$base/libc.elf").Hash -ne '8ee6e124993e1af26420cb455890fd002f5d6c7e78883c860ce45734e7d002bb') { throw 'Unexpected runtime ELF digest' }
$tool = $NativeTool
& $tool self --sign --in "$base/libc.elf" --out "$base/libc.prx"
Check
if ((Get-FileHash "$base/libc.prx").Hash -ne 'e6ff45d16adf687855cc3b33b0c8a4132b6504360b221e0a34c7e99fb3ba0036') { throw 'Unexpected runtime FSELF digest' }

$movieObjects = @()
foreach ($unit in (Get-ChildItem "$H264Checkout/src" -Filter '*.c')) {
    $obj = "$base/$($unit.BaseName).o"
    & $clang @target -DNDEBUG -c $unit.FullName -o $obj
    Check
    $movieObjects += $obj
}
& $clang @target -DNDEBUG -DANIT_PS5 "-I$H264Checkout/src" "-I$MiniMp4Checkout" -c "$src/movie.c" -o "$base/movie.o"
Check
# The menu is a 24-bit uncompressed Windows BMP. Embed top-down rows so SDL
# can wrap its read-only pixels without allocating a second 1080p image.
$bmp = [IO.File]::ReadAllBytes("$src/menu.bmp")
$offset = [BitConverter]::ToInt32($bmp,10)
if ($bmp.Length -lt 54 -or $bmp[0] -ne 66 -or $bmp[1] -ne 77 -or
    [BitConverter]::ToInt32($bmp,18) -ne 1920 -or [BitConverter]::ToInt32($bmp,22) -ne 1080 -or
    [BitConverter]::ToUInt16($bmp,28) -ne 24 -or [BitConverter]::ToInt32($bmp,30) -ne 0 -or
    $offset -lt 54 -or $bmp.Length - $offset -lt 1920*1080*3) { throw 'Expected 1080p BGR24 menu' }
$rows = [IO.File]::Create("$base/menu.bgr")
try {
    for ($y = 1079; $y -ge 0; $y--) { $rows.Write($bmp, $offset + $y * 5760, 5760) }
} finally { $rows.Dispose() }
& $clang @target -std=c11 -Wall -Wextra -Werror -c "$src/resume.c" -o "$base/resume.o"
Check
& $clang @target -std=c11 -Wall -Wextra -Werror -c "$src/lan.c" -o "$base/lan.o"
Check
$page = [IO.File]::ReadAllText("$src/receive.html")
foreach ($asset in @{ LOGO = 'logo-letter-white.png'; MASCOT = 'baki-pi/normal-sf.png' }.GetEnumerator()) {
    $bytes = [IO.File]::ReadAllBytes((Join-Path $Assets $asset.Value))
    $page = $page.Replace('{{' + $asset.Key + '}}', [Convert]::ToBase64String($bytes))
}
[IO.File]::WriteAllBytes("$base/receive-page.bin", [Text.Encoding]::UTF8.GetBytes($page + [char]0))
$pageAsm = @"
.section .rodata
.global anit_receive_page
anit_receive_page:
.incbin "$base/receive-page.bin"
"@
[IO.File]::WriteAllText("$base/receive-page.S",$pageAsm)
& $clang @target -c "$base/receive-page.S" -o "$base/receive-page.o"
Check
& $clang @target -std=c11 -Wall -Wextra -Werror -c "$src/bridge.c" -o "$base/bridge.o"
Check
& $clang @target -std=c11 -Wall -Wextra -Werror -c "$src/receive.c" -o "$base/receive.o"
Check
$asm = ".section .rodata" + [char]10 + ".global anit_menu_start, anit_menu_end" + [char]10 + "anit_menu_start:" + [char]10 + ".incbin " + [char]34 + "$base/menu.bgr" + [char]34 + [char]10 + "anit_menu_end:"
[IO.File]::WriteAllText("$base/menu.S",$asm)
& $clang @target -c "$base/menu.S" -o "$base/menu.o"
Check
& $clang @target -fplt -std=c11 -Wall -Wextra -Werror -c "$src/main.c" -o "$base/anit-title.o"
Check
$homebrew = "$sdk/target/user/homebrew"
$env:PKG_CONFIG_SYSROOT_DIR = "$sdk/target"
$env:PKG_CONFIG_LIBDIR = "$homebrew/lib/pkgconfig;$homebrew/libdata/pkgconfig"

$displayFlags = (& $pkgconf --static --dont-define-prefix --cflags sdl2).Trim() -split '\s+'
Check
$displayLibs = (& $pkgconf --static --dont-define-prefix --libs sdl2).Trim() -split '\s+'
Check
& $clang @target -fplt -std=c11 -Wall -Wextra -Werror @displayFlags -c "$src/display.c" -o "$base/anit-display.o"
Check
& $clangxx @target -std=c++20 -fno-exceptions -fno-rtti -c "$native/app_crt.cpp" -o "$base/app-crt.o"
Check
$stubs = @(Get-ChildItem "$sdk/target/lib" -Filter '*.so' |
    Where-Object { $_.Name -notin 'libkernel_stub_weak.so','libkernel_sys.so','libkernel_web.so' } |
    Sort-Object -Property Name -CaseSensitive | ForEach-Object FullName)
& "$compiler/ld.lld.exe" -m elf_x86_64 -pie -T "$native/ps5-pie.ld" --eh-frame-hdr -z max-page-size=0x4000 `
    -mllvm -emulated-tls --hash-style=gnu --version-script "$native/app-symbols.map" `
    -e _start "-Map=$base/display.map" "-L$sdk/target/lib" -o "$base/anit-graphics-pie.elf" "$base/app-crt.o" "$base/anit-title.o" "$base/anit-display.o" "$base/movie.o" "$base/lan.o" "$base/resume.o" "$base/receive.o" "$base/bridge.o" "$base/receive-page.o" "$base/menu.o" @movieObjects --gc-sections --as-needed --wrap=SDL_CreateRGBSurfaceWithFormat_REAL --wrap=nl_langinfo --wrap=___mb_cur_max --wrap=PS5_Keyboard_Init --wrap=PS5_Keyboard_Open --wrap=PS5_Keyboard_PumpEvents @displayLibs @stubs
Check
& $tool link --in "$base/anit-graphics-pie.elf" --out "$base/anit-graphics-native.elf" --stub-dir "$sdk/target/lib" `
   --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf
Check
& $tool self --sign --in "$base/anit-graphics-native.elf" --out "$base/graphics-eboot.bin" --magic 0x1D3D154F
Check
& $tool self --verify --file "$base/graphics-eboot.bin"
Check
