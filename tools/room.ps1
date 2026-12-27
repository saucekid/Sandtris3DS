# Joins an Azahar started by tools/duo.py to an emulated wireless room, through its own Multiplayer menu.
#   pwsh -File tools/room.ps1 -Id <process> -Nick <name> [-Port 24872] [-List]
param([Parameter(Mandatory)][int] $Id, [string] $Nick = "one", [int] $Port = 24872, [switch] $List)
Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
$A = [System.Windows.Automation.AutomationElement]; $T = [System.Windows.Automation.TreeScope]
$mine = [System.Windows.Automation.PropertyCondition]::new($A::ProcessIdProperty, $Id)
function Find([string] $name, [int] $tries = 40) {
    for ($i = 0; $i -lt $tries; $i++) {
        foreach ($w in $A::RootElement.FindAll($T::Children, $mine)) {
            foreach ($e in $w.FindAll($T::Subtree, [System.Windows.Automation.Condition]::TrueCondition)) { if ($e.Current.Name -like $name) { return $e } }
        }
        Start-Sleep -Milliseconds 150
    }
    throw "no '$name'"
}
Add-Type -Namespace W -Name U -MemberDefinition '[DllImport("user32.dll")] public static extern bool PostMessage(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l); [DllImport("user32.dll")] public static extern bool ScreenToClient(System.IntPtr h, ref System.Drawing.Point p);' -ReferencedAssemblies System.Drawing.Primitives, System.Runtime.InteropServices
# A click sent to the window itself: your mouse and what you are typing in stay as they are.
function Click($e) {
    $w = $e
    while ($w -and -not $w.Current.NativeWindowHandle) { $w = [System.Windows.Automation.TreeWalker]::ControlViewWalker.GetParent($w) }
    $h = [IntPtr] $w.Current.NativeWindowHandle
    $r = $e.Current.BoundingRectangle
    $p = [System.Drawing.Point]::new([int]($r.X + $r.Width / 2), [int]($r.Y + $r.Height / 2))
    [void][W.U]::ScreenToClient($h, [ref] $p)
    $l = [IntPtr](($p.Y -shl 16) -bor ($p.X -band 0xFFFF))
    foreach ($m in 0x200, 0x201, 0x202) { [void][W.U]::PostMessage($h, $m, [IntPtr] $(if ($m -eq 0x201) { 1 } else { 0 }), $l); Start-Sleep -Milliseconds 60 }
}
function Press($e) {
    $p = $null
    if ($e.TryGetCurrentPattern([System.Windows.Automation.InvokePattern]::Pattern, [ref] $p)) { $p.Invoke(); return }
    if ($e.TryGetCurrentPattern([System.Windows.Automation.ExpandCollapsePattern]::Pattern, [ref] $p)) { $p.Expand(); return }
    throw "cannot press '$($e.Current.Name)'"
}
if ($List) { Click (Find "Multiplayer"); Start-Sleep 1; foreach ($w in $A::RootElement.FindAll($T::Children, $mine)) { $w.FindAll($T::Subtree, [System.Windows.Automation.Condition]::TrueCondition) | ForEach-Object { "$($_.Current.ControlType.ProgrammaticName) | $($_.Current.Name) | $($_.Current.AutomationId)" } }; exit }
$ok = $null
for ($n = 0; -not $ok -and $n -lt 6; $n++) {
    try { $item = Find "Direct Connect to Room*" 1 } catch { Click (Find "Multiplayer"); Start-Sleep -Milliseconds 500; continue }      # the menu is shut
    if ($n % 2) { Press $item } else { Click $item }
    try { $ok = Find "Connect" 8 } catch { "not yet ($n)" }
}
if (-not $ok) { throw "the dialog did not open" }
$win = [System.Windows.Automation.TreeWalker]::ControlViewWalker.GetParent($ok)
$edits = @($win.FindAll($T::Subtree, [System.Windows.Automation.PropertyCondition]::new($A::ControlTypeProperty, [System.Windows.Automation.ControlType]::Edit)))
$edits | ForEach-Object { "$($_.Current.AutomationId) = $($_.Current.Name)" }
foreach ($e in $edits) {
    $v = $null
    if (-not $e.TryGetCurrentPattern([System.Windows.Automation.ValuePattern]::Pattern, [ref] $v)) { continue }
    if ($e.Current.AutomationId -like "*ip*") { $v.SetValue("127.0.0.1") }
    elseif ($e.Current.AutomationId -like "*port*") { $v.SetValue("$Port") }
    elseif ($e.Current.AutomationId -like "*nick*" -and -not $v.Current.IsReadOnly) { $v.SetValue($Nick) }
}
Press $ok
