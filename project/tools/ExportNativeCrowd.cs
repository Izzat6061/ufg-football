using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Text;
using System.Text.RegularExpressions;
using System.Globalization;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

// Deterministic conversion of the donor's existing baked VAT, not a new rig.
public static class ExportNativeCrowd {
  static readonly CultureInfo C=CultureInfo.InvariantCulture;
  static string F(float f){return f.ToString("0.000000",C);}
  static byte[] Hex(string s){var r=new byte[s.Length/2];for(int i=0;i<r.Length;i++)r[i]=Convert.ToByte(s.Substring(i*2,2),16);return r;}
  static float N(byte[] b,int p){return BitConverter.ToSingle(b,p);}
  public static string Run(string donor,string output){
    string text=File.ReadAllText(Path.Combine(donor,"Assets/Resources/UFGRealisticCrowd/LewisVAT.asset"));
    var blocks=Regex.Split(text,@"(?m)^--- !u!");
    string texture=blocks.First(b=>b.StartsWith("28 ")),mesh=blocks.First(b=>b.StartsWith("43 "));
    byte[] vat=Hex(Regex.Match(texture,@"_typelessdata: ([a-fA-F0-9]+)").Groups[1].Value);
    byte[] vertices=Hex(Regex.Match(mesh,@"_typelessdata: ([a-fA-F0-9]+)").Groups[1].Value);
    byte[] indices=Hex(Regex.Match(mesh,@"m_IndexBuffer: ([a-fA-F0-9]+)").Groups[1].Value);
    int count=int.Parse(Regex.Match(mesh,@"m_VertexCount: (\d+)").Groups[1].Value),stride=vertices.Length/count;
    var subs=Regex.Matches(mesh,@"firstByte: (\d+)\s+indexCount: (\d+)").Cast<Match>().ToArray();
    int[] material=new int[count];for(int s=0;s<subs.Length;s++){int start=int.Parse(subs[s].Groups[1].Value),n=int.Parse(subs[s].Groups[2].Value);for(int i=0;i<n;i++)material[BitConverter.ToUInt16(indices,start+i*2)]=s;}
    float[] minimum={-.5687944f,-.006990298f,-.32418105f},size={1.0522664f,2.0074198f,.99607646f};
    Func<int,int,float[]> position=(v,frame)=>{int p=(frame*33*1024+v)*4;return new[]{minimum[0]+vat[p]/255f*size[0],minimum[1]+vat[p+1]/255f*size[1],minimum[2]+vat[p+2]/255f*size[2]};};
    var groups=new Dictionary<string,int>();var representatives=new List<int>();int[] remap=new int[count];
    for(int v=0;v<count;v++){
      var p=position(v,67);float cell=p[1]>1.4f?.014f:.025f;
      string key=material[v]+":"+(int)Math.Floor(p[0]/cell)+":"+(int)Math.Floor(p[1]/cell)+":"+(int)Math.Floor(p[2]/cell)+":"+(int)Math.Floor(N(vertices,v*stride+24)*16)+":"+(int)Math.Floor(N(vertices,v*stride+28)*16);
      foreach(int pose in new[]{0,92}){var q=position(v,pose);key+=":"+((int)Math.Floor(q[0]/cell))+":"+((int)Math.Floor(q[1]/cell))+":"+((int)Math.Floor(q[2]/cell));}
      int index;if(!groups.TryGetValue(key,out index)){index=representatives.Count;groups.Add(key,index);representatives.Add(v);}remap[v]=index;
    }
    var faces=new List<int[]>();var seen=new HashSet<string>();
    for(int i=0;i<indices.Length;i+=6){int a=remap[BitConverter.ToUInt16(indices,i)],b=remap[BitConverter.ToUInt16(indices,i+2)],c=remap[BitConverter.ToUInt16(indices,i+4)];if(a==b||a==c||b==c)continue;var sorted=new[]{a,b,c};Array.Sort(sorted);if(seen.Add(string.Join(",",sorted)))faces.Add(new[]{a,b,c});}
    Directory.CreateDirectory(output);int rows=1;while(rows<(representatives.Count+1023)/1024)rows*=2;int height=rows*64;
    int[] starts={0,52,67,82},lengths={52,15,15,35};
    using(var image=new Bitmap(1024,height,PixelFormat.Format24bppRgb)){
      var data=image.LockBits(new Rectangle(0,0,1024,height),ImageLockMode.WriteOnly,PixelFormat.Format24bppRgb);byte[] pixels=new byte[data.Stride*height];
      for(int action=0;action<4;action++)for(int frame=0;frame<16;frame++)for(int v=0;v<representatives.Count;v++){
        int original=starts[action]+(frame*lengths[action]/16);int from=(original*33*1024+representatives[v])*4;int row=(action*16+frame)*rows+v/1024;int to=row*data.Stride+(v%1024)*3;
        pixels[to]=vat[from+2];pixels[to+1]=vat[from+1];pixels[to+2]=vat[from];
      }
      Marshal.Copy(pixels,0,data.Scan0,pixels.Length);image.UnlockBits(data);image.Save(Path.Combine(output,"crowd_vat.png"),ImageFormat.Png);
    }
    // Two donor diffuse sheets packed once; body submeshes retain their own UVs.
    var hair=new bool[subs.Length];var diagnostics=new StringBuilder();
    for(int s=0;s<subs.Length;s++){var ys=Enumerable.Range(0,count).Where(v=>material[v]==s).Select(v=>position(v,67)[1]).ToArray();float low=ys.Min(),high=ys.Max();hair[s]=s==3;diagnostics.AppendLine("Submesh "+s+" y="+low+".."+high);}
    using(var atlas=new Bitmap(2048,1024,PixelFormat.Format32bppArgb))using(var g=Graphics.FromImage(atlas)){
      g.Clear(Color.Transparent);g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
      using(var body=Image.FromFile(Path.Combine(donor,"Assets/Resources/UFGRealisticCrowd/Textures/Lewis_Body_Diffuse.png")))g.DrawImage(body,0,0,1024,1024);
      using(var head=Image.FromFile(Path.Combine(donor,"Assets/Resources/UFGRealisticCrowd/Textures/Lewis_Hair_Diffuse.png")))g.DrawImage(head,1024,0,1024,1024);
      atlas.Save(Path.Combine(output,"crowd_donor.png"),ImageFormat.Png);
    }
    var ase=new StringBuilder();ase.AppendLine("*3DSMAX_ASCIIEXPORT 200\n*MATERIAL_LIST {\n *MATERIAL_COUNT 1\n *MATERIAL 0 {\n *MATERIAL_NAME \"donor VAT supporter\"\n *MATERIAL_SHINE 0.05\n *MATERIAL_SHINESTRENGTH 0.0\n *MATERIAL_SELFILLUM 0.0\n *MAP_DIFFUSE {\n *BITMAP \"media/objects/crowd/crowd_donor.png\"\n }\n *MAP_BUMP {\n *BITMAP \"media/objects/crowd/crowd_vat.png\"\n }\n }\n}\n*GEOMOBJECT {\n *NODE_NAME \"donor VAT supporter\"\n *NODE_TM {\n *TM_ROW0 1 0 0\n *TM_ROW1 0 1 0\n *TM_ROW2 0 0 1\n *TM_ROW3 0 0 0\n }\n *MESH {");
    ase.AppendLine(" *MESH_NUMVERTEX "+representatives.Count+"\n *MESH_NUMFACES "+faces.Count+"\n *MESH_VERTEX_LIST {");
    for(int v=0;v<representatives.Count;v++){var p=position(representatives[v],67);ase.AppendLine(" *MESH_VERTEX "+v+" "+F(p[0])+" "+F(-p[2])+" "+F(p[1]));}ase.AppendLine(" }\n *MESH_FACE_LIST {");
    for(int f=0;f<faces.Count;f++){var a=faces[f];ase.AppendLine(" *MESH_FACE "+f+": A: "+a[0]+" B: "+a[1]+" C: "+a[2]+" AB: 1 BC: 1 CA: 1 *MESH_SMOOTHING 1 *MESH_MTLID 0");}ase.AppendLine(" }\n *MESH_NUMTVERTEX "+representatives.Count+"\n *MESH_TVERTLIST {");
    for(int v=0;v<representatives.Count;v++){int original=representatives[v];float u=N(vertices,original*stride+24),vv=N(vertices,original*stride+28);u=(u*.5f)+(hair[material[original]]?.5f:0);ase.AppendLine(" *MESH_TVERT "+v+" "+F(u)+" "+F(vv)+" "+(v+1));}ase.AppendLine(" }\n *MESH_NUMTVFACES "+faces.Count+"\n *MESH_TFACELIST {");
    for(int f=0;f<faces.Count;f++){var a=faces[f];ase.AppendLine(" *MESH_TFACE "+f+" "+a[0]+" "+a[1]+" "+a[2]);}ase.AppendLine(" }\n *MESH_NORMALS {");
    for(int f=0;f<faces.Count;f++){ase.AppendLine(" *MESH_FACENORMAL "+f+" 0 -1 0");foreach(int v in new[]{faces[f][0],faces[f][1],faces[f][2]}){int p=representatives[v]*stride;ase.AppendLine(" *MESH_VERTEXNORMAL "+v+" "+F(N(vertices,p+12))+" "+F(-N(vertices,p+20))+" "+F(N(vertices,p+16)));}}ase.AppendLine(" }\n }\n *MATERIAL_REF 0\n}");
    ase.Replace("*NODE_TM {\n *TM_ROW0", "*NODE_TM {\n *NODE_NAME \"donor VAT supporter\"\n *INHERIT_POS 0 0 0\n *INHERIT_ROT 0 0 0\n *INHERIT_SCL 0 0 0\n *TM_ROW0");
    // The engine's ASELoader requires SCENE_FILENAME before reading materials.
    // Keep this in the exporter, not just the generated asset, to prevent regressions.
    ase.Replace("*MATERIAL_LIST {", "*SCENE {\n *SCENE_FILENAME \"supporter.max\"\n}\n*MATERIAL_LIST {");
    File.WriteAllText(Path.Combine(output,"supporter.ase"),ase.ToString(),new UTF8Encoding(false));
    File.WriteAllText(Path.Combine(output,"supporter.object"),"<object>\n <geometry>\n <filename>supporter.ase</filename>\n <name>donor supporter</name>\n <properties>\n <dynamic>false</dynamic>\n <physicable>false</physicable>\n </properties>\n </geometry>\n</object>\n",new UTF8Encoding(false));
    string report="Donor VAT: "+count+" -> "+representatives.Count+" vertices; 50264 -> "+faces.Count+" triangles; "+rows+" rows/frame; 64 frames; texture 1024x"+height+"\n"+diagnostics;
    File.WriteAllText(Path.Combine(output,"conversion.txt"),report,new UTF8Encoding(false));return report;
  }
}
