// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-17; see MODIFICATIONS.md and NOTICE-UFG.md.
// Compile actual production classes; substitute only Android UI and JNI boundaries.
const fs=require('fs'),path=require('path'),cp=require('child_process');
const root=path.resolve(__dirname,'../..'),out=path.join(root,'project/verification/room_controller_stubs'),classes=path.join(out,'classes');
const sources={
 'android/os/Looper.java':`package android.os;public final class Looper{private static final Looper MAIN=new Looper();public static Looper getMainLooper(){return MAIN;}}`,
 'android/os/SystemClock.java':`package android.os;public final class SystemClock{public static long uptimeMillis(){return System.nanoTime()/1000000L;}}`,
 'android/os/Handler.java':`package android.os;import java.util.*;public final class Handler{
 private static final class Entry{final Runnable r;final long at;Entry(Runnable r,long at){this.r=r;this.at=at;}}
 private static final List<Entry> queue=new ArrayList<>();public Handler(Looper l){}
 public boolean post(Runnable r){return postDelayed(r,0);}public boolean postDelayed(Runnable r,long delay){synchronized(queue){queue.add(new Entry(r,SystemClock.uptimeMillis()+delay));}return true;}
 public void removeCallbacks(Runnable r){synchronized(queue){queue.removeIf(e->e.r==r);}}
 public static void drainReady(){for(int n=0;n<100;n++){Entry ready=null;synchronized(queue){for(Entry e:queue)if(e.at<=SystemClock.uptimeMillis()){ready=e;break;}if(ready!=null)queue.remove(ready);}if(ready==null)return;ready.r.run();}throw new AssertionError("busy callback loop");}
 public static void clear(){synchronized(queue){queue.clear();}}}`, 
 'android/content/DialogInterface.java':`package android.content;public interface DialogInterface{interface OnClickListener{void onClick(DialogInterface d,int which);}}`,
 'android/app/AlertDialog.java':`package android.app;import android.content.DialogInterface;public final class AlertDialog implements DialogInterface{
 public static volatile Builder last;public static final class Builder{
 private DialogInterface.OnClickListener positive;public Builder(Object activity){}
 public Builder setTitle(CharSequence s){return this;}public Builder setMessage(CharSequence s){return this;}public Builder setView(Object view){return this;}
 public Builder setPositiveButton(CharSequence s,DialogInterface.OnClickListener c){positive=c;return this;}public Builder setNegativeButton(CharSequence s,DialogInterface.OnClickListener c){return this;}
 public Builder setItems(CharSequence[] s,DialogInterface.OnClickListener c){return this;}public AlertDialog show(){last=this;return new AlertDialog();}
 public void positive(){if(positive==null)throw new AssertionError("no positive callback");positive.onClick(new AlertDialog(),0);}}}`, 
 'android/widget/EditText.java':`package android.widget;public final class EditText{public static String nextText="";private final String text;public EditText(Object activity){text=nextText;}public void setSingleLine(boolean b){}public void setHint(CharSequence s){}public void setInputType(int t){}public CharSequence getText(){return text;}}`,
 'android/text/InputType.java':`package android.text;public interface InputType{int TYPE_CLASS_PHONE=3;}`,
 'android/text/TextUtils.java':`package android.text;public final class TextUtils{public static String join(CharSequence d,Iterable<?> values){StringBuilder b=new StringBuilder();for(Object v:values){if(b.length()>0)b.append(d);b.append(v);}return b.toString();}}`,
 'org/json/JSONObject.java':`package org.json;public final class JSONObject{public static int constructors;public JSONObject(String value){constructors++;throw new UnsupportedOperationException("JSON display path is not part of this connection test");}public String optString(String key){throw new UnsupportedOperationException();}public boolean optBoolean(String key){throw new UnsupportedOperationException();}public JSONObject put(String key,Object value){throw new UnsupportedOperationException();}}`,
 'org/libsdl/app/UFGActivity.java':`package org.libsdl.app;public final class UFGActivity{
 static volatile int flags,beginCalls,peerEvents,lostEvents;static volatile String lastStatus="";static volatile byte[] peerRoster;private static byte[] roster;
 static void reset(byte[] bytes){flags=beginCalls=peerEvents=lostEvents=0;lastStatus="";peerRoster=null;roster=bytes;}
 static byte[] nativeRoomRoster(){return roster.clone();}static byte[] nativeRoomPoll(){return null;}static int nativeRoomFlags(){return flags;}
 static void nativeRoomBegin(int role){flags=role;beginCalls++;}static void nativeRoomReceive(int type,byte[] data){}
 static synchronized void nativeRoomEvent(int type,byte[] bytes,String text){lastStatus=text;if(type==100){peerRoster=bytes.clone();peerEvents++;flags|=64;}if(type==101){lostEvents++;flags|=32;}}
 }`
};
fs.mkdirSync(classes,{recursive:true});const files=[];
for(const [relative,text] of Object.entries(sources)){const file=path.join(out,relative);fs.mkdirSync(path.dirname(file),{recursive:true});fs.writeFileSync(file,text);files.push(file);}
const jdk=process.argv[2]||'C:/Program Files/Eclipse Adoptium/jdk-17.0.20.101-hotspot';
const actual=['UFGRoomController','UFGLanTransport','UFGRoomJoinState'].map(n=>path.join(root,'project/app/src/main/java/org/libsdl/app',n+'.java'));
cp.execFileSync(path.join(jdk,'bin/javac.exe'),['-encoding','UTF-8','-source','8','-target','8','-Xlint:-options','-d',classes,...files,...actual,path.join(root,'project/tests/UFGRoomControllerRaceTest.java')],{cwd:root,stdio:'inherit'});
cp.execFileSync(path.join(jdk,'bin/java.exe'),['-cp',classes,'org.libsdl.app.UFGRoomControllerRaceTest'],{cwd:root,stdio:'inherit'});
