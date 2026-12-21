using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Globalization;
public static class FixCrowdSeams {
 public static string Run(string path){
  var culture=CultureInfo.InvariantCulture;int changed=0;
  var blocks=Regex.Split(File.ReadAllText(path),@"(?=\*GEOMOBJECT \{)");
  for(int b=1;b<blocks.Length;b++){
   if(Regex.Match(blocks[b],@"\*MATERIAL_REF (\d+)").Groups[1].Value!="30")continue;
   // Existing panel ends crossed a spectator's torso (fractional U=.41).
   // Shift the whole panel phase to a seat boundary; retain UV density/scale.
   var first=Regex.Match(blocks[b],@"\*MESH_TVERT\s+\d+\s+([-\d.]+)");
   if(!first.Success)throw new Exception("Missing crowd UV");
   double start=double.Parse(first.Groups[1].Value,culture);
   double shift=Math.Round(start*6)/6-start;
   blocks[b]=Regex.Replace(blocks[b],@"(\*MESH_TVERT\s+\d+\s+)([-\d.]+)",m=>m.Groups[1].Value+(double.Parse(m.Groups[2].Value,culture)+shift).ToString("0.000000",culture));
   changed++;
  }
  File.WriteAllText(path,string.Concat(blocks),new UTF8Encoding(false));
  return "Aligned "+changed+" crowd panel edges to gaps between seats; geometry and scale unchanged";
 }
}
