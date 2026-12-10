# 10.12.2026: begehbares Gelände (Landpunkte aus dem Spiel, alle 20 m, Boden > 1 m; Datei land_punkte.json aus einem Engine-Lauf) durch dieselbe Thin-Plate-Spline wie UVaelWorldMap auf die gemalte Karte. Rot = passt, Blau = Gelände auf gemaltem Meer, Grün = gemaltes Land ohne Gelände. Ergebnis Docs/Karte/formpruefung_<Datum>.png
Add-Type -AssemblyName System.Drawing
$root = 'C:\Projekte\Vael'; $S = 'C:\Users\boris\AppData\Local\Temp\claude\s\354869785200'
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
public static class TPS2 {
  static double K(double r2){ return r2>1e-12 ? 0.5*r2*Math.Log(r2) : 0; }
  public static double[][] Solve(double[] wx,double[] wy,double[] u,double[] v,double s){ int c=wx.Length, n=c+3; var res=new double[2][];
    for(int t=0;t<2;t++){ var A=new double[n,n]; var B=new double[n];
      for(int i=0;i<c;i++){ for(int j=0;j<c;j++) A[i,j]=K((wx[i]-wx[j])*(wx[i]-wx[j])+(wy[i]-wy[j])*(wy[i]-wy[j]))+(i==j?s:0);
        A[i,c]=1; A[i,c+1]=wx[i]; A[i,c+2]=wy[i]; A[c,i]=1; A[c+1,i]=wx[i]; A[c+2,i]=wy[i]; B[i]= t==0?u[i]:v[i]; }
      for(int col=0;col<n;col++){ int p=col; for(int r=col+1;r<n;r++) if(Math.Abs(A[r,col])>Math.Abs(A[p,col])) p=r;
        for(int k=0;k<n;k++){ var tmp=A[col,k]; A[col,k]=A[p,k]; A[p,k]=tmp; } var tb=B[col]; B[col]=B[p]; B[p]=tb;
        for(int r=col+1;r<n;r++){ double f=A[r,col]/A[col,col]; for(int k=col;k<n;k++) A[r,k]-=f*A[col,k]; B[r]-=f*B[col]; } }
      for(int r=n-1;r>=0;r--){ double sum=B[r]; for(int k=r+1;k<n;k++) sum-=A[r,k]*B[k]; B[r]=sum/A[r,r]; } res[t]=B; }
    return res; }
  public static double Eval(double[] w,double[] wx,double[] wy,double x,double y){ int c=wx.Length; double v=w[c]+w[c+1]*x+w[c+2]*y;
    for(int i=0;i<c;i++) v+=w[i]*K((x-wx[i])*(x-wx[i])+(y-wy[i])*(y-wy[i])); return v; }
}
"@
$j = Get-Content "$root\Scripts\Data\Welt\Vael_Karte_Gemalt.json" -Raw -Encoding UTF8 | ConvertFrom-Json
$used = @($j.anchors | Where-Object { -not $_.aus })
$wx = [double[]]($used | % { $_.world[0] / 1e5 }); $wy = [double[]]($used | % { $_.world[1] / 1e5 })
$u = [double[]]($used | % { $_.picture[0] }); $v = [double[]]($used | % { $_.picture[1] })
$sol = [TPS2]::Solve($wx, $wy, $u, $v, 0.02)
$rows = [string[]]@([IO.File]::ReadAllLines("$root\Scripts\Data\Welt\Vael_Karte_Gemalt_Land.txt") | Where-Object { $_ }); $N = $rows.Length
function IsLand($pu, $pv) { $x=[int][math]::Floor($pu/1024*$N); $y=[int][math]::Floor($pv/1024*$N); if($x -lt 0 -or $y -lt 0 -or $x -ge $N -or $y -ge $N){return $false}; return $rows[$y][$x] -eq '1' }
$pts = Get-Content "$S\land_punkte.json" -Raw | ConvertFrom-Json
$pic = New-Object System.Drawing.Bitmap ([System.Drawing.Bitmap]::FromFile("$root\$($j.picture)"))
$g = [System.Drawing.Graphics]::FromImage($pic)
$red = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(90, 220, 30, 30)); $blue = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(200, 30, 60, 230))
$cover = New-Object 'bool[]' ($N*$N); $sea = 0; $all = 0
foreach ($p in $pts) { $X = $p[0] / 1e5; $Y = $p[1] / 1e5
  $pu = [TPS2]::Eval($sol[0], $wx, $wy, $X, $Y); $pv = [TPS2]::Eval($sol[1], $wx, $wy, $X, $Y); $all++
  $land = IsLand $pu $pv; if (-not $land) { $sea++ }
  $g.FillRectangle($(if ($land) { $red } else { $blue }), [float]($pu - 1.5), [float]($pv - 1.5), [float]3, [float]3)
  $cx=[int]($pu/1024*$N); $cy=[int]($pv/1024*$N); for($dy=-3;$dy -le 3;$dy++){for($dx=-3;$dx -le 3;$dx++){$xx=$cx+$dx;$yy=$cy+$dy; if($xx -ge 0 -and $yy -ge 0 -and $xx -lt $N -and $yy -lt $N){$cover[$yy*$N+$xx]=$true}}} }
$green = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(170, 20, 200, 60)); $paintedLand = 0; $missing = 0; $px = 1024.0 / $N
for ($y = 0; $y -lt $N; $y++) { for ($x = 0; $x -lt $N; $x++) { if ($rows[$y][$x] -ne '1') { continue }; $paintedLand++
  if (-not $cover[$y*$N+$x]) { $missing++; $g.FillRectangle($green, [float]($x*$px), [float]($y*$px), [float]$px, [float]$px) } } }
"Gelaendepunkte $all, davon auf gemaltem Meer $sea ({0:P1}); gemaltes Land {1} Zellen, ohne Gelaende darunter {2} ({3:P1})" -f ($sea/$all), $paintedLand, $missing, ($missing/$paintedLand)
$big = New-Object System.Drawing.Bitmap 2048, 2048; $g2 = [System.Drawing.Graphics]::FromImage($big); $g2.InterpolationMode = 'HighQualityBicubic'; $g2.DrawImage($pic, 0, 0, 2048, 2048)
$big.Save("$root\Docs\Karte\formpruefung_2026-12-10.png"); "ok"
