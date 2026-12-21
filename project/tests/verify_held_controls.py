"""Run the actual UFGControls event adapter with deterministic Android stubs.

This is a host regression, not an Android device/emulator performance test.
"""
from pathlib import Path
import subprocess
import shutil

project = Path(__file__).resolve().parents[1]
out = project / 'verification' / 'held_controls'
src = out / 'src'
classes = out / 'classes'
src.mkdir(parents=True, exist_ok=True)
classes.mkdir(parents=True, exist_ok=True)
files = {
'android/graphics/Canvas.java': 'package android.graphics; public class Canvas {}',
'android/os/SystemClock.java': '''package android.os; public class SystemClock {
 public static long now; public static long uptimeMillis(){return now;}}''',
'android/util/Log.java': 'package android.util; public class Log {public static int i(String a,String b){return 0;}}',
'android/view/HapticFeedbackConstants.java': 'package android.view; public class HapticFeedbackConstants {public static final int KEYBOARD_TAP=1;}',
'android/view/InputDevice.java': 'package android.view; public class InputDevice {public static final int SOURCE_TOUCHSCREEN=4098;}',
'android/view/WindowInsets.java': '''package android.view; public class WindowInsets {
 final int l,t; public WindowInsets(int l,int t){this.l=l;this.t=t;}
 public int getSystemWindowInsetLeft(){return l;}public int getSystemWindowInsetTop(){return t;}
 public int getSystemWindowInsetRight(){return 0;}public int getSystemWindowInsetBottom(){return 0;}}''',
'android/view/View.java': '''package android.view; import java.util.*; import android.os.SystemClock;
 public class View {
 public static final int GONE=8,VISIBLE=0,IMPORTANT_FOR_ACCESSIBILITY_NO=2;
 public int w=2400,h=1080,l,t,r,b; public View(Object context){}
 static final Map<Runnable,Long> jobs=new HashMap<>();
 public void setWillNotDraw(boolean v){}public void setVisibility(int v){}public void setFocusable(boolean v){}
 public void setImportantForAccessibility(int v){}public int getWidth(){return w;}public int getHeight(){return h;}
 public int getPaddingLeft(){return l;}public int getPaddingTop(){return t;}public int getPaddingRight(){return r;}public int getPaddingBottom(){return b;}
 public void setPadding(int l,int t,int r,int b){this.l=l;this.t=t;this.r=r;this.b=b;}
 public void removeCallbacks(Runnable r){jobs.remove(r);}public void post(Runnable r){postDelayed(r,0);}
 public void postDelayed(Runnable r,long ms){jobs.put(r,SystemClock.now+ms);}
 public static void until(long at){while(true){Runnable next=null;long time=Long.MAX_VALUE;for(Map.Entry<Runnable,Long> e:jobs.entrySet())if(e.getValue()<time){time=e.getValue();next=e.getKey();}if(next==null||time>at)break;jobs.remove(next);SystemClock.now=time;next.run();}SystemClock.now=at;}
 public View getParent(){return this;}public void requestDisallowInterceptTouchEvent(boolean v){}public void requestUnbufferedDispatch(MotionEvent e){}
 public boolean performHapticFeedback(int v){return true;}public boolean performClick(){return true;}
 public WindowInsets onApplyWindowInsets(WindowInsets i){return i;}protected void onSizeChanged(int w,int h,int ow,int oh){}
 protected void onDetachedFromWindow(){}public boolean onTouchEvent(MotionEvent e){return false;}}
''',
'android/view/MotionEvent.java': '''package android.view; public class MotionEvent {
 public static final int ACTION_DOWN=0,ACTION_UP=1,ACTION_MOVE=2,ACTION_CANCEL=3,ACTION_POINTER_DOWN=5,ACTION_POINTER_UP=6,ACTION_POINTER_INDEX_SHIFT=8;
 public static class PointerProperties {public int id,toolType;}public static final int TOOL_TYPE_FINGER=1;
 public static class PointerCoords {public float x,y,pressure,size;}
 int action;int[] ids;float[] x,y;
 public MotionEvent(int a,int[] ids,float[] x,float[] y){action=a;this.ids=ids;this.x=x;this.y=y;}
 public int getActionMasked(){return action&255;}public int getActionIndex(){return action>>8;}
 public int getPointerId(int i){return ids[i];}public int getPointerCount(){return ids.length;}public float getX(int i){return x[i];}public float getY(int i){return y[i];}
 public static MotionEvent obtain(long d,long n,int a,float x,float y,int m){return new MotionEvent(a,new int[]{0},new float[]{x},new float[]{y});}
 public static MotionEvent obtain(long d,long n,int a,int count,PointerProperties[] p,PointerCoords[] c,int m,int b,float xp,float yp,int dev,int edge,int source,int flags){int[] ids=new int[count];float[] x=new float[count],y=new float[count];for(int i=0;i<count;i++){ids[i]=p[i].id;x[i]=c[i].x;y[i]=c[i].y;}return new MotionEvent(a,ids,x,y);}
 public void recycle(){} }
''',
'org/libsdl/app/UFGActivity.java': '''package org.libsdl.app; import java.util.*; import android.os.SystemClock;
 public class UFGActivity {
 static int context=1;static float x,y;static int mask,count;static boolean live;static long last;
 public Object getAssets(){return null;}public void command(String a,String b){}
 static int nativeControlState(){return context;}
 static void nativeSnapshot(float nx,float ny,int m,boolean p,float c){x=nx;y=ny;mask=m;live=p;count++;last=SystemClock.now;}
 }
''',
'org/libsdl/app/UFGGameCanvas.java': '''package org.libsdl.app; class UFGGameCanvas {
 static int uploads;UFGGameCanvas(Object assets){}void begin(float x,float y){}void submit(int w,int h){uploads++;}}
''',
'org/libsdl/app/UFGControlScene.java': '''package org.libsdl.app; class UFGControlScene {
 static void draw(UFGGameCanvas s,UFGControlLayout l,UFGGestureState g,float w,float h,boolean p,boolean d,boolean c,int a,long n){} }
''',
'org/libsdl/app/UFGHeldControlsTest.java': '''package org.libsdl.app;
 import android.os.SystemClock;import android.view.*;
 public class UFGHeldControlsTest {
 static void check(boolean v,String m){if(!v)throw new AssertionError(m);}
 static void event(UFGControls c,int a,int[] ids,float[] x,float[] y){check(c.onTouchEvent(new MotionEvent(a,ids,x,y)),"controls accept event");}
 static void held(){check(UFGActivity.y<-.99f&&(UFGActivity.mask&16)!=0,"stick forward and sprint retained");}
 public static void main(String[] args){
  UFGControls c=new UFGControls(new UFGActivity());c.setPlaying(true);View.until(1000);
  // Nonsequential IDs and reordered pointer indices are deliberate.
  event(c,0,new int[]{19},new float[]{240},new float[]{800});
  event(c,2,new int[]{19},new float[]{240},new float[]{730});
  event(c,5|(1<<8),new int[]{19,3},new float[]{240,2227.2f},new float[]{730,864});held();
  int start=UFGActivity.count,draws=UFGGameCanvas.uploads;
  View.until(11000);held();check(UFGActivity.count-start>=89&&UFGActivity.count-start<=100,"bounded 100ms held reconciliation");
  check(UFGGameCanvas.uploads==draws,"stationary ten-second hold has zero mesh uploads");
  // Reproduce a native input-mode reset with a motionless physical thumb.
  UFGActivity.x=UFGActivity.y=0;UFGActivity.mask=0;View.until(11120);held();
  for(int i=0;i<120;i++){
   UFGActivity.context=(i%2==0?3:1);c.refreshContext();
   event(c,2,new int[]{3,19},new float[]{2227.2f,240},new float[]{864,730});held();
  }
  c.h=1040;c.onSizeChanged(2400,1040,2400,1080);held();
  event(c,2,new int[]{3,19},new float[]{2227.2f,240},new float[]{864,730});held();
  c.onApplyWindowInsets(new WindowInsets(36,24));
  event(c,2,new int[]{19,3},new float[]{240,2227.2f},new float[]{730,864});held();
  event(c,6|(1<<8),new int[]{19,3},new float[]{240,2227.2f},new float[]{730,864});
  check(UFGActivity.y<-.99f&&UFGActivity.mask==0,"lifting sprint leaves joystick owned by ID19");
  View.until(13000);check(UFGActivity.y<-.99f,"holding joystick after sprint lift remains active");
  event(c,1,new int[]{19},new float[]{240},new float[]{730});
  check(UFGActivity.x==0&&UFGActivity.y==0&&UFGActivity.mask==0,"UP stops immediately");
  int released=UFGActivity.count;View.until(15000);check(released==UFGActivity.count,"no held heartbeat or ghost movement after release");
  event(c,0,new int[]{7},new float[]{240},new float[]{800});event(c,2,new int[]{7},new float[]{240},new float[]{730});
  event(c,3,new int[]{7},new float[]{240},new float[]{730});
  check(UFGActivity.y==0,"CANCEL stops immediately");released=UFGActivity.count;View.until(17000);check(released==UFGActivity.count,"CANCEL never revives movement");
  event(c,0,new int[]{11},new float[]{240},new float[]{800});event(c,2,new int[]{11},new float[]{240},new float[]{730});c.suspend();View.until(18000);check(UFGActivity.y==0,"background suspends movement");
  c.resumeControls();View.until(19000);check(UFGActivity.y==0,"resume needs a real new touch");
  c.setPlaying(false);check(!UFGActivity.live&&UFGActivity.y==0,"menu stops gameplay input");
  System.out.println("PASS actual UFGControls adapter: 10s stationary joystick+sprint, 120 context/pointer-index changes, native reset recovery <=112ms, relayout and inset preservation, independent lifts, UP/CANCEL/pause lifecycle; zero stationary canvas uploads. Android stubs, not phone FPS.");
 }
}
'''
}
for name, code in files.items():
    p=src/name
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(code, encoding='utf-8')
for name in ('UFGControls','UFGGestureState','UFGControlLayout','UFGControlFrameState','UFGControlPollState','UFGControlInputState'):
    shutil.copyfile(project/'app/src/main/java/org/libsdl/app'/f'{name}.java',src/'org/libsdl/app'/f'{name}.java')
subprocess.run(['javac','-encoding','UTF-8','-d',str(classes)]+[str(p) for p in src.rglob('*.java')],check=True)
subprocess.run(['java','-cp',str(classes),'org.libsdl.app.UFGHeldControlsTest'],check=True)
