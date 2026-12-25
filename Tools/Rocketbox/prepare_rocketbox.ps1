# Copies the Rocketbox soldiers (a download of github.com/microsoft/Microsoft-Rocketbox) into a staging folder,
# halving the 2048 px textures and dropping the "_acu" suffix so every texture is <material slot>_color / _normal.
param([string]$Src = "F:\source\repos\rocketbox_src", [string]$Out = "F:\source\repos\rocketbox_stage")
Add-Type -TypeDefinition @"
using System; using System.IO;
public static class Tga {
  public static void Shrink(string src, string dst, int max) {
    byte[] d = File.ReadAllBytes(src);
    if (d[2] != 2 || d[0] != 0) throw new Exception("not a plain TGA: " + src);
    int w = d[12] | d[13] << 8, h = d[14] | d[15] << 8, n = d[16] / 8, k = 1;
    while (Math.Max(w, h) / k > max) k *= 2;
    int W = w / k, H = h / k;
    byte[] o = new byte[18 + W * H * n];
    Array.Copy(d, o, 18);
    o[12] = (byte)W; o[13] = (byte)(W >> 8); o[14] = (byte)H; o[15] = (byte)(H >> 8);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) for (int c = 0; c < n; c++) {
      int s = 0;
      for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) s += d[18 + ((y * k + j) * w + x * k + i) * n + c];
      o[18 + (y * W + x) * n + c] = (byte)(s / (k * k));
    }
    File.WriteAllBytes(dst, o);
  }
}
"@
New-Item -ItemType Directory -Force "$Out\Textures", "$Out\Meshes", "$Out\Anims" | Out-Null
foreach ($f in Get-ChildItem "$Src\Assets\Avatars" -Recurse -Filter *.tga) { [Tga]::Shrink($f.FullName, "$Out\Textures\$($f.Name -replace '_acu', '')", 1024) }
Get-ChildItem "$Src\Assets\Avatars" -Recurse -Filter *.fbx | Copy-Item -Destination "$Out\Meshes"
foreach ($f in Get-ChildItem "$Src\Assets\Animations" -Recurse -Filter *.fbx) { Copy-Item $f.FullName "$Out\Anims\$($f.Name -replace '\.max', '')" }
"{0} textures, {1} meshes, {2} animations" -f @(Get-ChildItem "$Out\Textures").Count, @(Get-ChildItem "$Out\Meshes").Count, @(Get-ChildItem "$Out\Anims").Count
