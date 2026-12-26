$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms

Add-Type @'
using System;
using System.Runtime.InteropServices;

public static class UiNative {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }

    [DllImport("user32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    public static extern IntPtr FindWindow(string lpClassName, string lpWindowName);
    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")]
    public static extern bool GetClientRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")]
    public static extern bool SetWindowPos(IntPtr hWnd, IntPtr hWndInsertAfter, int X, int Y, int cx, int cy, uint uFlags);
    [DllImport("user32.dll")]
    public static extern bool PrintWindow(IntPtr hwnd, IntPtr hdcBlt, uint nFlags);
    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")]
    public static extern uint GetDpiForWindow(IntPtr hwnd);
    [DllImport("user32.dll")]
    public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")]
    private static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetClassName(IntPtr hWnd, System.Text.StringBuilder lpClassName, int nMaxCount);
    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);
    private delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct DEVMODE {
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
        public short dmSpecVersion;
        public short dmDriverVersion;
        public short dmSize;
        public short dmDriverExtra;
        public int dmFields;
        public int dmPositionX;
        public int dmPositionY;
        public int dmDisplayOrientation;
        public int dmDisplayFixedOutput;
        public short dmColor;
        public short dmDuplex;
        public short dmYResolution;
        public short dmTTOption;
        public short dmCollate;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
        public short dmLogPixels;
        public int dmBitsPerPel;
        public int dmPelsWidth;
        public int dmPelsHeight;
        public int dmDisplayFlags;
        public int dmDisplayFrequency;
        public int dmICMMethod;
        public int dmICMIntent;
        public int dmMediaType;
        public int dmDitherType;
        public int dmReserved1;
        public int dmReserved2;
        public int dmPanningWidth;
        public int dmPanningHeight;
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern bool EnumDisplaySettings(string deviceName, int modeNum, ref DEVMODE devMode);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int ChangeDisplaySettings(ref DEVMODE devMode, uint flags);

    private static DEVMODE NewDevMode() {
        DEVMODE dm = new DEVMODE();
        dm.dmSize = (short)Marshal.SizeOf(typeof(DEVMODE));
        dm.dmDeviceName = "";
        dm.dmFormName = "";
        return dm;
    }

    public static string TrySetLargeDisplay() {
        DEVMODE current = NewDevMode();
        if (!EnumDisplaySettings(null, -1, ref current)) return "current mode unavailable";
        string before = current.dmPelsWidth + "x" + current.dmPelsHeight;
        if (current.dmPelsWidth >= 1400 && current.dmPelsHeight >= 900) return "kept " + before;
        int[,] wanted = { { 1920, 1080 }, { 1600, 1200 }, { 1600, 900 }, { 1440, 900 } };
        for (int w = 0; w < wanted.GetLength(0); ++w) {
            DEVMODE candidate = NewDevMode();
            for (int i = 0; EnumDisplaySettings(null, i, ref candidate); ++i) {
                if (candidate.dmBitsPerPel != 32) continue;
                if (candidate.dmPelsWidth != wanted[w, 0] || candidate.dmPelsHeight != wanted[w, 1]) continue;
                int result = ChangeDisplaySettings(ref candidate, 0);
                if (result == 0) return "changed " + before + " -> " + candidate.dmPelsWidth + "x" + candidate.dmPelsHeight;
            }
        }
        return "no larger mode accepted; kept " + before;
    }

    public static IntPtr FindMainWindowForProcess(uint processId) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((hWnd, lParam) => {
            uint windowPid;
            GetWindowThreadProcessId(hWnd, out windowPid);
            if (windowPid == processId) {
                var name = new System.Text.StringBuilder(256);
                GetClassName(hWnd, name, name.Capacity);
                if (name.ToString() == "Lumetra_MainWindowClass") {
                    found = hWnd;
                    return false;
                }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
'@

$repo = (Get-Location).Path
$exe = Join-Path $repo 'build\Release\Lumetra.exe'
$outDir = Join-Path $repo 'ui-shots'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$logPath = Join-Path $outDir 'ui-check.log'
Set-Content -Path $logPath -Value ''

function Write-Log([string]$Message) {
    Write-Host $Message
    Add-Content -Path $logPath -Value $Message
}

$script:scale = 1.0
$script:hwnd = [IntPtr]::Zero

function Get-WindowRectValue {
    $r = [UiNative+RECT]::new()
    [UiNative]::GetWindowRect($script:hwnd, [ref]$r) | Out-Null
    return $r
}

function Get-ClientRectValue {
    $r = [UiNative+RECT]::new()
    [UiNative]::GetClientRect($script:hwnd, [ref]$r) | Out-Null
    return $r
}

function Save-Shot([string]$Name) {
    for ($attempt = 0; $attempt -lt 3; $attempt++) {
        $r = Get-WindowRectValue
        $w = $r.Right - $r.Left
        $h = $r.Bottom - $r.Top
        $bmp = New-Object System.Drawing.Bitmap -ArgumentList $w, $h
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $hdc = $g.GetHdc()
        $ok = [UiNative]::PrintWindow($script:hwnd, $hdc, 2)
        $g.ReleaseHdc($hdc)
        $g.Dispose()

        $sum = 0
        $count = 0
        $stepX = [Math]::Max(1, [int]($w / 16))
        $stepY = [Math]::Max(1, [int]($h / 16))
        for ($x = 0; $x -lt $w; $x += $stepX) {
            for ($y = 0; $y -lt $h; $y += $stepY) {
                $c = $bmp.GetPixel($x, $y)
                $sum += [int]$c.R + [int]$c.G + [int]$c.B
                $count += 3
            }
        }
        $avg = if ($count -gt 0) { [Math]::Round($sum / $count, 1) } else { 0 }
        if ($avg -lt 2 -and $attempt -lt 2) {
            $bmp.Dispose()
            Start-Sleep -Milliseconds 800
            continue
        }
        $path = Join-Path $outDir ($Name + '.png')
        $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
        $bmp.Dispose()
        Write-Log ("shot {0} {1}x{2} printWindow={3} avg={4}" -f $Name, $w, $h, $ok, $avg)
        return
    }
}

function Click-Dip([double]$DipX, [double]$DipY) {
    $px = [int][Math]::Round($DipX * $script:scale)
    $py = [int][Math]::Round($DipY * $script:scale)
    $lp = [IntPtr](($py -shl 16) -bor ($px -band 0xFFFF))
    [UiNative]::PostMessage($script:hwnd, 0x0200, [IntPtr]::Zero, $lp) | Out-Null
    Start-Sleep -Milliseconds 150
    [UiNative]::PostMessage($script:hwnd, 0x0201, [IntPtr]1, $lp) | Out-Null
    Start-Sleep -Milliseconds 80
    [UiNative]::PostMessage($script:hwnd, 0x0202, [IntPtr]::Zero, $lp) | Out-Null
    Start-Sleep -Milliseconds 1000
    Write-Log ("click dip=({0},{1}) px=({2},{3})" -f $DipX, $DipY, $px, $py)
}

function Set-OuterSize([int]$W, [int]$H) {
    $r = Get-WindowRectValue
    [UiNative]::SetWindowPos($script:hwnd, [IntPtr]::Zero, $r.Left, $r.Top, $W, $H, 0x0004 -bor 0x0010) | Out-Null
    Start-Sleep -Milliseconds 1200
    $wr = Get-WindowRectValue
    $cr = Get-ClientRectValue
    Write-Log ("resize request={0}x{1} outer={2}x{3} client={4}x{5}" -f $W, $H, ($wr.Right - $wr.Left), ($wr.Bottom - $wr.Top), $cr.Right, $cr.Bottom)
}

$script:proc = $null
try {
    Get-Process -Name Lumetra -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
    Write-Log ("display: " + [UiNative]::TrySetLargeDisplay())
    Start-Sleep -Milliseconds 1500
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $exe
    $psi.Arguments = '--log'
    $psi.WorkingDirectory = $repo
    $psi.UseShellExecute = $false
    $script:proc = [System.Diagnostics.Process]::Start($psi)
    Write-Log ("started pid={0} session={1} scriptSession={2}" -f $script:proc.Id, $script:proc.SessionId, [System.Diagnostics.Process]::GetCurrentProcess().SessionId)

    for ($i = 0; $i -lt 80; $i++) {
        Start-Sleep -Milliseconds 500
        if ($script:proc.HasExited) {
            Write-Log ("process exited early code={0}" -f $script:proc.ExitCode)
            break
        }
        $script:hwnd = [UiNative]::FindMainWindowForProcess([uint32]$script:proc.Id)
        if ($script:hwnd -ne [IntPtr]::Zero) { break }
        $script:proc.Refresh()
    }
    if ($script:hwnd -eq [IntPtr]::Zero -and -not $script:proc.HasExited) {
        $script:proc.Refresh()
        Write-Log ("MainWindowHandle={0}" -f $script:proc.MainWindowHandle)
    }
    if ($script:hwnd -eq [IntPtr]::Zero) {
        $appLog = Join-Path $repo 'lumetra.log'
        if (Test-Path $appLog) {
            Copy-Item -Path $appLog -Destination (Join-Path $outDir 'lumetra.log') -Force
            Get-Content -Path $appLog | ForEach-Object { Write-Log ("app: " + $_) }
        } else {
            Write-Log 'no lumetra.log was written'
        }
        throw 'Lumetra main window did not appear.'
    }

    Start-Sleep -Seconds 3
    [UiNative]::ShowWindow($script:hwnd, 9) | Out-Null
    [UiNative]::SetForegroundWindow($script:hwnd) | Out-Null
    Start-Sleep -Milliseconds 1000

    $dpi = [UiNative]::GetDpiForWindow($script:hwnd)
    if ($dpi -eq 0) { $dpi = 96 }
    $script:scale = $dpi / 96.0
    Write-Log ("dpi={0} scale={1}" -f $dpi, $script:scale)

    $wr = Get-WindowRectValue
    $cr = Get-ClientRectValue
    $defaultOuterW = $wr.Right - $wr.Left
    $defaultOuterH = $wr.Bottom - $wr.Top
    Write-Log ("default outer={0}x{1} client={2}x{3} pos=({4},{5})" -f $defaultOuterW, $defaultOuterH, $cr.Right, $cr.Bottom, $wr.Left, $wr.Top)
    $screen = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
    Write-Log ("screen={0}x{1}" -f $screen.Width, $screen.Height)

    $minOuterW = [int][Math]::Round(1020 * $script:scale)
    $minOuterH = [int][Math]::Round(740 * $script:scale)

    Save-Shot 'startup'

    # Monitor -> Utilities tab.
    Click-Dip 90 147
    Click-Dip 250 408
    Save-Shot 'monitor-default'
    Set-OuterSize $minOuterW $minOuterH
    Save-Shot 'monitor-min'
    Set-OuterSize $defaultOuterW $defaultOuterH

    # Game Profiles -> first library row (VALORANT) -> Utilities tab.
    Click-Dip 90 195
    Click-Dip 320 240
    Click-Dip 530 408
    Save-Shot 'game-default'
    Set-OuterSize $minOuterW $minOuterH
    Save-Shot 'game-min'
    Set-OuterSize $defaultOuterW $defaultOuterH
}
catch {
    Write-Log ("ERROR: " + $_.Exception.Message)
    throw
}
finally {
    if ($script:proc -and -not $script:proc.HasExited) {
        Stop-Process -Id $script:proc.Id -Force -ErrorAction SilentlyContinue
    }
}
