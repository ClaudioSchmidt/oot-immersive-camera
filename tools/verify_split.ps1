# Second, independent check of tools/head_split.py output with SwitchToolbox's BFRES library (Syroot NSW.Bfres).
# Windows PowerShell 5.1 (the library is .NET Framework):
#   powershell -NoProfile -File tools\verify_split.ps1 -Model Player_Adult
# Needs work\tools\SwitchToolbox and work\split\ExternalBinaryString.bfres (decompressed Shader/ExternalBinaryString.bfres.zs;
# head_split.py writes it). Compares original (work\split\orig\<Model>.bfres) and work\split\raw\<Model>.bfres.
param([string]$Model = 'Player_Adult')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$tb = Join-Path $root 'work\tools\SwitchToolbox'
[void][Reflection.Assembly]::LoadFrom("$tb\Syroot.BinaryData.dll"); [void][Reflection.Assembly]::LoadFrom("$tb\Syroot.Maths.dll")
[void][Reflection.Assembly]::LoadFrom("$tb\Syroot.NintenTools.NSW.Bfres.dll")
$split = Join-Path $root 'work\split'
[void](New-Object Syroot.NintenTools.NSW.Bfres.ResFile("$split\ExternalBinaryString.bfres"))
function Load($p) { $r = New-Object Syroot.NintenTools.NSW.Bfres.ResFile($p); $r.Models[0] }
$a = Load "$split\orig\$Model.bfres" 6>$null
$b = Load "$split\raw\$Model.bfres" 6>$null
$bad = 0
function Fail($m) { $script:bad++; Write-Output "FAIL $m" }
Write-Output ("{0}: original shapes {1} materials {2} vbufs {3}; split shapes {4} materials {5} vbufs {6}" -f $Model,
  $a.Shapes.Count, $a.Materials.Count, $a.VertexBuffers.Count, $b.Shapes.Count, $b.Materials.Count, $b.VertexBuffers.Count)

function MatSig($m) {
  $t = ($m.TextureRefs | % { "$_" }) -join ','
  $sm = ($m.Samplers | % { "$_" }) -join ','
  $sa = $m.ShaderAssign
  $sh = "$($sa.ShaderArchiveName)/$($sa.ShadingModelName) " + (($sa.ShaderOptions | % { "$_" }) -join ',') + ' ' +
        (($sa.SamplerAssigns | % { "$_" }) -join ',') + ' ' + (($sa.AttribAssigns | % { "$_" }) -join ',')
  $ri = ($m.RenderInfos | % { $r = $_; $v = switch ("$($r.Type)") { 'Int32' { $r.GetValueInt32s() } 'Single' { $r.GetValueSingles() } default { $r.GetValueStrings() } }; $r.Name + '=' + ($v -join '|') }) -join ';'
  $p = ($m.ShaderParams | % { $_.Name }) -join ','
  $src = if ($m.ShaderParamData) { [BitConverter]::ToString($m.ShaderParamData) } else { '' }
  $vf = if ($m.VolatileFlags) { [BitConverter]::ToString($m.VolatileFlags) } else { '' }
  "$($m.Flags) | $t | $sm | $sh | $ri | $p | $src | $vf | $($m.ParamIndices -join ',')"
}
function Tris($sh, $lod) {
  $me = $sh.Meshes[$lod]
  $ix = $me.GetIndices() | Select-Object -First $me.SubMeshes[0].Count
  $l = New-Object System.Collections.Generic.List[string]
  for ($i = 0; $i -lt $ix.Count; $i += 3) { $l.Add("$($ix[$i]),$($ix[$i+1]),$($ix[$i+2])") }
  $l
}
foreach ($sh in $b.Shapes) {
  if ($sh.Name -notmatch '_Head$') { continue }
  $on = $sh.Name -replace '_Head$', ''
  $o = $a.Shapes | ? { $_.Name -eq $on }
  $t = $b.Shapes | ? { $_.Name -eq $on }
  $mo = $a.Materials[$o.MaterialIndex]; $mh = $b.Materials[$sh.MaterialIndex]
  if ($mh.Name -ne ($mo.Name + '_Head')) { Fail "$($sh.Name): material $($mh.Name)" }
  $so = MatSig $mo; $sn = MatSig $mh
  if ($so -ne $sn) { Fail "$($mh.Name): differs from $($mo.Name)" } elseif ($so.Length -lt 200) { Fail "$($mh.Name): material signature too short ($($so.Length))" }
  $vo = $a.VertexBuffers[$o.VertexBufferIndex]; $vh = $b.VertexBuffers[$sh.VertexBufferIndex]
  if ($vh.VertexCount -ne $vo.VertexCount -or $vh.Attributes.Count -ne $vo.Attributes.Count) { Fail "$($sh.Name): vertex buffer" }
  $rows = @()
  for ($k = 0; $k -lt $o.Meshes.Count; $k++) {
    $all = Tris $o $k; $tt = Tris $t $k; $hh = @(Tris $sh $k | ? { $_ -ne '0,0,0' })   # 0,0,0: placeholder of an empty LOD
    $x = @($tt) + @($hh) | Sort-Object; $y = @($all) | Sort-Object
    if (Compare-Object $x $y -SyncWindow 0) { Fail "$($sh.Name) LOD $k`: tunic + head != original" }
    $rows += "LOD$k $($all.Count) = $($tt.Count) + $($hh.Count)"
  }
  Write-Output ("  {0,-56} {1}" -f $sh.Name, ($rows -join ', '))
}
if ($bad) { Write-Output "$bad problem(s)"; exit 1 } else { Write-Output "OK" }
