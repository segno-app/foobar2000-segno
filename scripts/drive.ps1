<#
.SYNOPSIS
  Shows the Segno panel, steers it with posted messages, takes pictures, and ends it again. The real mouse and keyboard stay free,
  and only the process that the script itself started is ever ended.
.DESCRIPTION
  Without -Foobar the test program shows the panel in a window of its own, with invented music in the place of Segno. With it a test
  copy of foobar2000 does: a portable one of its own whose Columns UI layout has the Segno panel.
  While no screen is connected (a Remote Desktop session that was left), Windows does not always take up what a panel draws, most of all
  when the computer is busy: from its start, or after a change of size, every picture is black or shows what was there before. Another
  change of size helps.
  Steps are separated by ";", places are logical pixels from the panel's upper left corner, keys are numbers (VK_...):
    size W H    m X Y   click X Y   right X Y   twice X Y   drag X Y X2 Y2   hold X Y X2 Y2 (a drag that is not let go)   wheel X Y NOTCHES   key [ctrl+][alt+][shift+]VK
    wait MS     shot NAME (a picture of the window with its menus)     stat [NAME] (frames since the last stat, and the time each took)
    text WORDS (typed into the text field that has the keyboard)
.EXAMPLE
  scripts\drive.ps1 -Test still -Pictures D:\pictures -Steps "wait 500; shot home"
.EXAMPLE
  scripts\drive.ps1 -Foobar D:\test\foobar2000.exe -Install Release -Pictures D:\pictures -Steps "size 1400 890; click 1346 24; wait 400; shot queue"
#>
param(
    [string]$Foobar,
    [Parameter(Mandatory)] [string]$Steps,
    [string]$Pictures = '.',
    [ValidateSet('Debug', 'Release')] [string]$Install, # puts this build into the test copy first; without -Foobar the build to show, usually Release
    # With or without movements, whatever Windows says. The others are for the invented music: Windows' light mode, 3,000 albums, a light cover that plays, an
    # open queue, a DJ that plays, nothing queued, long names, an artist's albums in one list by year, answers that come late or fail, another device that plays or was lost, and the sign-in page, also after Segno has signed this computer out.
    [ValidateSet('moving', 'still', 'signed-out', 'refused', 'many', 'day', 'light', 'queue', 'slow', 'fails', 'elsewhere', 'lost', 'dj', 'empty', 'long', 'by-year')] [string[]]$Test = @()
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public static class SegnoDrive {
    public delegate bool Each(IntPtr window, IntPtr l);
    public struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32")] static extern bool EnumWindows(Each e, IntPtr l);
    [DllImport("user32")] static extern bool EnumChildWindows(IntPtr parent, Each e, IntPtr l);
    [DllImport("user32")] static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32")] static extern int GetWindowThreadProcessId(IntPtr window, out int process);
    [DllImport("user32", CharSet = CharSet.Unicode)] static extern int GetClassName(IntPtr window, StringBuilder s, int n);
    [DllImport("user32")] static extern bool AttachThreadInput(int from, int to, bool on);
    [DllImport("kernel32")] static extern int GetCurrentThreadId();
    [DllImport("user32")] static extern bool GetKeyboardState(byte[] s);
    [DllImport("user32")] static extern bool SetKeyboardState(byte[] s);
    [DllImport("user32")] public static extern bool PostMessage(IntPtr window, int m, IntPtr w, IntPtr l);
    [DllImport("user32")] public static extern IntPtr GetAncestor(IntPtr window, int which);
    [DllImport("user32")] public static extern int GetDpiForWindow(IntPtr window);
    [DllImport("user32")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
    [DllImport("user32")] public static extern bool GetWindowRect(IntPtr window, out Rect r);
    [DllImport("user32")] public static extern bool PrintWindow(IntPtr window, IntPtr dc, int flags);
    [DllImport("user32")] public static extern bool ShowWindow(IntPtr window, int how);
    [DllImport("user32")] public static extern bool SetWindowPos(IntPtr window, IntPtr after, int x, int y, int w, int h, int flags);
    [DllImport("user32", CharSet = CharSet.Unicode)] public static extern IntPtr GetProp(IntPtr window, string name);
    [DllImport("user32")] static extern IntPtr GetFocus();
    // Keys and letters for the window in the panel that has the keyboard, for example a text field.
    public static IntPtr Focus(IntPtr window) {
        int p, to = GetWindowThreadProcessId(window, out p), me = GetCurrentThreadId();
        AttachThreadInput(me, to, true);
        IntPtr f = GetFocus();
        AttachThreadInput(me, to, false);
        return f == IntPtr.Zero ? window : f;
    }
    // The window and the menus over it, the last one on top.
    public static IntPtr[] Shown(IntPtr window, int process) {
        var all = new System.Collections.Generic.List<IntPtr>();
        EnumWindows((w, l) => {
            int p; GetWindowThreadProcessId(w, out p);
            var s = new StringBuilder(99); GetClassName(w, s, 99);
            if (p == process && s.ToString() == "foo_segno_menu" && IsWindowVisible(w)) all.Insert(0, w);
            return true;
        }, IntPtr.Zero);
        all.Insert(0, window);
        return all.ToArray();
    }
    public static IntPtr Panel(int process) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((w, l) => {
            int p; GetWindowThreadProcessId(w, out p);
            if (p == process) EnumChildWindows(w, (c, k) => {
                var s = new StringBuilder(99); GetClassName(c, s, 99);
                if (s.ToString() == "foo_segno_panel") found = c;
                return true;
            }, IntPtr.Zero);
            return true;
        }, IntPtr.Zero);
        return found;
    }
    // The panel asks Windows which of Ctrl, Alt and Shift are held, so they are set in its thread's own keyboard state.
    public static void Key(IntPtr window, int key, int[] held) {
        int p, to = GetWindowThreadProcessId(window, out p), me = GetCurrentThreadId();
        AttachThreadInput(me, to, true);
        var before = new byte[256]; GetKeyboardState(before);
        var now = (byte[])before.Clone(); foreach (int h in held) now[h] = 0x80;
        SetKeyboardState(now);
        bool alt = Array.IndexOf(held, 0x12) >= 0;
        PostMessage(window, alt ? 0x104 : 0x100, (IntPtr)key, (IntPtr)(alt ? 0x20000001 : 1));
        System.Threading.Thread.Sleep(100);
        SetKeyboardState(before);
        AttachThreadInput(me, to, false);
    }
}
'@

$out = "$(Split-Path -Parent $PSScriptRoot)\out"
if ($Foobar) {
    $program = (Resolve-Path $Foobar).ProviderPath
    $folder = Split-Path -Parent $program
    if (-not (Test-Path "$folder\portable_mode_enabled")) { throw 'Not a portable foobar2000: it would use the settings of the one you listen with' }
    if (Get-Process foobar2000 -ErrorAction SilentlyContinue | Where-Object Path -eq $program) { throw "$program runs already" }
    if ($Install) {
        $to = "$folder\profile\user-components-x64\foo_segno"
        New-Item -ItemType Directory -Force $to | Out-Null
        Copy-Item "$out\$Install\foo_segno.dll", "$out\$Install\segno_bridge.dll" $to
    }
} else {
    $program = "$out\$(if ($Install) { $Install } else { 'Release' })\foo_segno_tests.exe"
}
New-Item -ItemType Directory -Force $Pictures | Out-Null
$Pictures = (Resolve-Path $Pictures).ProviderPath
[void][SegnoDrive]::SetProcessDpiAwarenessContext([IntPtr]-4)

$before = $env:FOO_SEGNO_TEST
$env:FOO_SEGNO_TEST = (@('steered') + $Test) -join ','
$process = if ($Foobar) { Start-Process $program -PassThru } else { Start-Process $program '--show' -PassThru -WindowStyle Hidden }
$env:FOO_SEGNO_TEST = $before
try {
    $panel = [IntPtr]::Zero
    for ($i = 0; $i -lt 80 -and $panel -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $panel = [SegnoDrive]::Panel($process.Id) }
    if ($panel -eq [IntPtr]::Zero) { throw 'No Segno panel: is it in the layout, and does foobar2000 ask something at its start?' }
    Start-Sleep 1
    $window = [SegnoDrive]::GetAncestor($panel, 2)
    $scale = [SegnoDrive]::GetDpiForWindow($panel) / 96
    function Send-Mouse([int]$message, [double]$x, [double]$y, [int]$w = 0) {
        [void][SegnoDrive]::PostMessage($panel, $message, [IntPtr]$w, [IntPtr](([int]($y * $scale) -shl 16) -bor ([int]($x * $scale) -band 0xFFFF)))
    }
    function Get-Count([string]$name) { [SegnoDrive]::GetProp($panel, $name).ToInt64() }
    $frames = Get-Count frames; $spent = Get-Count spent; $clock = [Diagnostics.Stopwatch]::StartNew()
    foreach ($step in $Steps -split ';' | ForEach-Object Trim | Where-Object { $_ }) {
        $do, $a = $step -split '\s+'
        $a = @($a)
        switch ($do) {
            # 4: shown, also when it was started minimised, and the keyboard stays where it is.
            size { [void][SegnoDrive]::ShowWindow($window, 4); [void][SegnoDrive]::SetWindowPos($window, [IntPtr]::Zero, 0, 0, [int]([double]$a[0] * $scale), [int]([double]$a[1] * $scale), 0x16) }
            m { Send-Mouse 0x200 $a[0] $a[1] }
            { $_ -in 'click', 'twice' } {
                Send-Mouse 0x200 $a[0] $a[1]; Send-Mouse 0x201 $a[0] $a[1] 1; Send-Mouse 0x202 $a[0] $a[1]
                if ($do -eq 'twice') { Send-Mouse 0x203 $a[0] $a[1] 1; Send-Mouse 0x202 $a[0] $a[1] }
            }
            right { Send-Mouse 0x200 $a[0] $a[1]; Send-Mouse 0x204 $a[0] $a[1] 2; Send-Mouse 0x205 $a[0] $a[1] }
            { $_ -in 'drag', 'hold' } {
                $x, $y, $x2, $y2 = [double[]]$a
                Send-Mouse 0x200 $x $y; Send-Mouse 0x201 $x $y 1
                for ($i = 1; $i -le 20; $i++) { Send-Mouse 0x200 ($x + ($x2 - $x) * $i / 20) ($y + ($y2 - $y) * $i / 20) 1; Start-Sleep -Milliseconds 15 }
                if ($do -eq 'drag') { Send-Mouse 0x202 $x2 $y2 }
            }
            wheel { Send-Mouse 0x200 $a[0] $a[1]; Send-Mouse 0x20A $a[0] $a[1] ([int]$a[2] * 120 * 65536) }
            key {
                $keys = $a[0] -split '\+'
                $held = @($keys | Select-Object -SkipLast 1 | ForEach-Object { @{ ctrl = 0x11; alt = 0x12; shift = 0x10 }[$_] })
                [SegnoDrive]::Key([SegnoDrive]::Focus($panel), [int]$keys[-1], [int[]]$held)
            }
            text { foreach ($letter in ($step -replace '^text\s').ToCharArray()) { [void][SegnoDrive]::PostMessage([SegnoDrive]::Focus($panel), 0x102, [IntPtr][int]$letter, [IntPtr]1) } }
            wait { Start-Sleep -Milliseconds ([int]$a[0]) }
            stat {
                $f = Get-Count frames; $s = Get-Count spent; $n = $f - $frames
                if ($a) { '{0}: {1} frames in {2:n1} s{3}' -f $a[0], $n, $clock.Elapsed.TotalSeconds, $(if ($n) { ', {0:n1} ms each' -f (($s - $spent) / 1000 / $n) }) }
                $frames = $f; $spent = $s; $clock.Restart()
            }
            shot {
                # Just after a frame, so that the next one is not caught half drawn. At rest none comes.
                $last = Get-Count frames; $waited = [Diagnostics.Stopwatch]::StartNew()
                while ((Get-Count frames) -eq $last -and $waited.ElapsedMilliseconds -lt 50) {}
                $places = foreach ($w in [SegnoDrive]::Shown($window, $process.Id)) {
                    $r = New-Object SegnoDrive+Rect
                    [void][SegnoDrive]::GetWindowRect($w, [ref]$r)
                    [pscustomobject]@{ Window = $w; Left = $r.Left; Top = $r.Top; Right = $r.Right; Bottom = $r.Bottom }
                }
                $left, $top = ($places | Measure-Object Left -Minimum).Minimum, ($places | Measure-Object Top -Minimum).Minimum
                $right, $bottom = ($places | Measure-Object Right -Maximum).Maximum, ($places | Measure-Object Bottom -Maximum).Maximum
                $whole = New-Object Drawing.Bitmap ([int]($right - $left)), ([int]($bottom - $top))
                $all = [Drawing.Graphics]::FromImage($whole)
                $ground = New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(13, 11, 12))
                foreach ($p in $places) {
                    $picture = New-Object Drawing.Bitmap ($p.Right - $p.Left), ($p.Bottom - $p.Top)
                    $g = [Drawing.Graphics]::FromImage($picture)
                    $dc = $g.GetHdc(); [void][SegnoDrive]::PrintWindow($p.Window, $dc, 2); $g.ReleaseHdc($dc) # 2: also what Direct3D shows
                    # Windows leaves out what has exactly the colour 13, 11, 12 and gives black there: a dark ground gets holes.
                    $picture.MakeTransparent([Drawing.Color]::Black)
                    $all.FillRectangle($ground, [int]($p.Left - $left), [int]($p.Top - $top), $picture.Width, $picture.Height)
                    $all.DrawImageUnscaled($picture, [int]($p.Left - $left), [int]($p.Top - $top))
                    $g.Dispose(); $picture.Dispose()
                }
                $whole.Save((Join-Path $Pictures "$($a[0]).png"))
                $ground.Dispose(); $all.Dispose(); $whole.Dispose()
            }
            default { throw "Unknown step: $step" }
        }
    }
} finally {
    if (-not $process.HasExited) {
        # Windows does not always know which one the main window is.
        if ($window) { [void][SegnoDrive]::PostMessage($window, 0x10, [IntPtr]::Zero, [IntPtr]::Zero) } else { [void]$process.CloseMainWindow() }
        if (-not $process.WaitForExit(10000)) { Stop-Process -Id $process.Id -Force; Write-Warning "$program did not close and was stopped" }
    }
}
