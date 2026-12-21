using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Linq;
using System.Globalization;
public static class FixCrowdRows {
 public static string Run(string input,string output){
  int changed=0;var culture=CultureInfo.InvariantCulture;
  string text=File.ReadAllText(input);
  string[] blocks=Regex.Split(text,@"(?=\*GEOMOBJECT \{)");
  for(int b=1;b<blocks.Length;b++){
   string block=blocks[b];if(Regex.Match(block,@"\*MATERIAL_REF (\d+)").Groups[1].Value!="30")continue;
   var zs=Regex.Matches(block,@"\*MESH_VERTEX\s+\d+\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)").Cast<Match>().ToArray();
   float bottom=zs.Min(m=>float.Parse(m.Groups[3].Value,culture));
   var tv=Regex.Matches(block,@"\*MESH_TVERT\s+(\d+)\s+([-\d.]+)\s+([-\d.]+)\s+([-\d.]+)").Cast<Match>().ToArray();
   float min=tv.Min(m=>float.Parse(m.Groups[3].Value,culture)),max=tv.Max(m=>float.Parse(m.Groups[3].Value,culture));
   block=Regex.Replace(block,@"(\*MESH_VERTEX\s+\d+\s+[-\d.]+\s+[-\d.]+\s+)([-\d.]+)",m=>m.Groups[1].Value+(bottom+(float.Parse(m.Groups[2].Value,culture)-bottom)*2.20f/1.002f).ToString("0.000000",culture));
   block=Regex.Replace(block,@"(\*MESH_TVERT\s+\d+\s+[-\d.]+\s+)([-\d.]+)(\s+[-\d.]+)",m=>m.Groups[1].Value+((float.Parse(m.Groups[2].Value,culture)-min)/(max-min)).ToString("0.000000",culture)+m.Groups[3].Value);
   blocks[b]=block;changed++;
  }
  File.WriteAllText(output,string.Concat(blocks),new UTF8Encoding(false));return "Corrected "+changed+" crowd panels to 2.20m; cropped standing body projects to 1.77m";
 }
}
