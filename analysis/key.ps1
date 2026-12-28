# key.ps1 <process id> <virtual key>: a real key press for that process's window (WM_KEYDOWN / WM_KEYUP)
param([int]$Id,[int]$Vk)
Add-Type @'
using System;using System.Runtime.InteropServices;
public class K{[DllImport("user32.dll")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);[DllImport("user32.dll")]public static extern uint MapVirtualKey(uint c,uint t);}
'@
$h=(Get-Process -Id $Id).MainWindowHandle; $sc=[K]::MapVirtualKey($Vk,0)
[void][K]::PostMessage($h,0x100,[IntPtr]$Vk,[IntPtr](1 -bor ($sc -shl 16))); Start-Sleep -Milliseconds 60
[void][K]::PostMessage($h,0x101,[IntPtr]$Vk,[IntPtr]([int64]0xC0000001 -bor ($sc -shl 16)))
