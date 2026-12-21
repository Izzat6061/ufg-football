using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Security.Cryptography;

// Packaging/verification helper only; it is never compiled into the game.
public static class UFGArchivePackager {
    static readonly byte[] buffer=new byte[128*1024];
    sealed class Record { public long Length; public string Hash; }
    static string HashBytes(byte[] bytes) { return BitConverter.ToString(bytes).Replace("-", "").ToLowerInvariant(); }
    static string CopyAndHash(Stream input, Stream output, out long length) {
        length=0;
        using(SHA256 sha=SHA256.Create()) {
            int count;
            while((count=input.Read(buffer,0,buffer.Length))>0) {
                if(output!=null)output.Write(buffer,0,count);
                sha.TransformBlock(buffer,0,count,buffer,0);length+=count;
            }
            sha.TransformFinalBlock(buffer,0,0);return HashBytes(sha.Hash);
        }
    }
    static void CheckName(string name) {
        if(String.IsNullOrEmpty(name)||name.StartsWith("/")||name.Contains("\\")||name.Contains(":"))throw new InvalidDataException("Unsafe ZIP name: "+name);
        foreach(string part in name.Split('/'))if(part==".."||part==".")throw new InvalidDataException("Unsafe ZIP name: "+name);
    }
    public static string Pack(string originalZip,string sourceRoot,string outputZip,string originalPrefix,string prefix,string[] files) {
        if(File.Exists(outputZip))throw new IOException("Choose a new ZIP output path: "+outputZip);
        var records=new Dictionary<string,Record>(StringComparer.Ordinal);
        int deps=0;
        using(var original=ZipFile.OpenRead(originalZip))
        using(var output=ZipFile.Open(outputZip,ZipArchiveMode.Create)) {
            foreach(var entry in original.Entries) {
                if(!entry.FullName.StartsWith(originalPrefix+"deps/",StringComparison.Ordinal)||entry.Name.Length==0)continue;
                string relative=entry.FullName.Substring(originalPrefix.Length),name=prefix+relative;CheckName(name);
                var destination=output.CreateEntry(name,CompressionLevel.Optimal);destination.LastWriteTime=entry.LastWriteTime;
                long length;string hash;
                using(var input=entry.Open())using(var target=destination.Open())hash=CopyAndHash(input,target,out length);
                records.Add(name,new Record{Length=length,Hash=hash});deps++;
                if(deps%4000==0)Console.WriteLine("Packaged dependencies: "+deps);
            }
            if(deps==0)throw new InvalidDataException("Original ZIP contains no dependency files.");
            foreach(string relative in files) {
                CheckName(relative);string name=prefix+relative;CheckName(name);
                string path=Path.GetFullPath(Path.Combine(sourceRoot,relative.Replace('/',Path.DirectorySeparatorChar)));
                if(!path.StartsWith(Path.GetFullPath(sourceRoot)+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException("Source leaves project: "+path);
                var destination=output.CreateEntry(name,CompressionLevel.Optimal);
                long length;string hash;
                using(var input=File.OpenRead(path))using(var target=destination.Open())hash=CopyAndHash(input,target,out length);
                records.Add(name,new Record{Length=length,Hash=hash});
            }
        }
        Console.WriteLine("ZIP created; verifying every file against its source SHA256.");
        long total=0;int count=0;var seen=new HashSet<string>(StringComparer.Ordinal);
        using(var archive=ZipFile.OpenRead(outputZip)) {
            foreach(var entry in archive.Entries) {
                CheckName(entry.FullName);
                if(entry.FullName.EndsWith(".apk",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException("APK must be delivered separately: "+entry.FullName);
                if(!seen.Add(entry.FullName))throw new InvalidDataException("Duplicate ZIP entry: "+entry.FullName);
                Record expected;
                if(!records.TryGetValue(entry.FullName,out expected))throw new InvalidDataException("Unexpected ZIP entry: "+entry.FullName);
                long length;string hash;
                using(var input=entry.Open())hash=CopyAndHash(input,null,out length);
                if(hash!=expected.Hash||length!=expected.Length||length!=entry.Length)throw new InvalidDataException("ZIP verification failed: "+entry.FullName);
                total+=length;count++;
                if(count%4000==0)Console.WriteLine("Verified ZIP files: "+count);
            }
        }
        if(count!=records.Count)throw new InvalidDataException("Missing ZIP files.");
        string checksum;long zipLength;
        using(var input=File.OpenRead(outputZip))checksum=CopyAndHash(input,null,out zipLength);
        return "PASS: "+count+" files; "+deps+" dependency files; "+total+" uncompressed bytes; "+zipLength+" ZIP bytes. SHA256 "+checksum;
    }
}
