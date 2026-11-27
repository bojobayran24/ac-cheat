param([string]$Out = 'C:\Users\PC\Desktop\mod\ac_cheat\build\shot.png')
$src = @'
using System;
using System.Drawing;
using System.Runtime.InteropServices;
public class Shot {
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
    public static string Grab(IntPtr h, string path) {
        if (IsIconic(h)) ShowWindow(h, 9);
        SetForegroundWindow(h);
        System.Threading.Thread.Sleep(700);
        RECT r; GetWindowRect(h, out r);
        int w = r.R - r.L, ht = r.B - r.T;
        using (var bmp = new Bitmap(w, ht))
        using (var g = Graphics.FromImage(bmp)) {
            g.CopyFromScreen(r.L, r.T, 0, 0, new Size(w, ht));
            bmp.Save(path, System.Drawing.Imaging.ImageFormat.Png);
        }
        return w + "x" + ht;
    }
}
'@
Add-Type -TypeDefinition $src -ReferencedAssemblies System.Drawing
$p = Get-Process ac_client -ErrorAction Stop
$size = [Shot]::Grab($p.MainWindowHandle, $Out)
Write-Output ("captured " + $size + " -> " + $Out)
