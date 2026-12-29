# How much people stand out in the pictures of CheckMatch.ps1 -Tour Look: the colour difference (Lab, 1976) between the
# middle of the body and the wall on both sides of it. Around 10 is hard to see at a glance, 30 is plain.
param([Parameter(Mandatory)][string]$Folder)
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;using System.Drawing;
public static class Look{
 static double F(double t){return t>0.008856?Math.Pow(t,1/3.0):7.787*t+16/116.0;}
 static double G(byte v){double c=v/255.0;return c<=0.04045?c/12.92:Math.Pow((c+0.055)/1.055,2.4);}
 public static double[] Lab(Bitmap b,double x0,double y0,double x1,double y1){
  double r=0,g=0,u=0;int n=0;
  for(int y=Math.Max(0,(int)y0);y<Math.Min(b.Height,(int)Math.Ceiling(y1));y++)for(int x=Math.Max(0,(int)x0);x<Math.Min(b.Width,(int)Math.Ceiling(x1));x++){var c=b.GetPixel(x,y);r+=G(c.R);g+=G(c.G);u+=G(c.B);n++;}
  if(n==0)return new double[]{0,0,0};r/=n;g/=n;u/=n;
  double X=F((0.4124*r+0.3576*g+0.1805*u)/0.9505),Y=F(0.2126*r+0.7152*g+0.0722*u),Z=F((0.0193*r+0.1192*g+0.9505*u)/1.089);
  return new double[]{116*Y-16,500*(X-Y),200*(Y-Z)};}
 public static double Off(double[] a,double[] b){return Math.Sqrt((a[0]-b[0])*(a[0]-b[0])+(a[1]-b[1])*(a[1]-b[1])+(a[2]-b[2])*(a[2]-b[2]));}
}
'@
$All=@{0=@();1=@()}
foreach($L in Select-String -LiteralPath (Join-Path $Folder 'solo.log') -Pattern 'OPERATOR_LOOK (\S+) team=(\d) x=(-?\d+) top=(-?\d+) low=(-?\d+)'){
    $V=$L.Matches[0].Groups;$File=Join-Path $Folder ($V[1].Value+'.png');if(!(Test-Path $File)){continue}
    $B=[Drawing.Bitmap]::FromFile($File);$X=[double]$V[3].Value;$T=[double]$V[4].Value;$H=[double]$V[5].Value-$T
    $Body=[Look]::Lab($B,$X-.09*$H,$T+.16*$H,$X+.09*$H,$T+.80*$H)
    $D=foreach($S in -1,1){[Look]::Off($Body,[Look]::Lab($B,$X+$S*.44*$H-.08*$H,$T+.16*$H,$X+$S*.44*$H+.08*$H,$T+.80*$H))}
    $B.Dispose();$Least=($D | Measure-Object -Minimum).Minimum;$All[[int]$V[2].Value]+=$Least
    '{0,-18} {1,-6} {2,5:N1}   body L {3:N0}' -f $V[1].Value,$(if($V[2].Value -eq '0'){'blue'}else{'orange'}),$Least,$Body[0]
}
foreach($T in 0,1){$M=$All[$T] | Measure-Object -Average -Minimum;'{0}: average {1:N1}, worst {2:N1}' -f $(if($T){'orange'}else{'blue'}),$M.Average,$M.Minimum}
