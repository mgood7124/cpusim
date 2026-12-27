package org.cpusim;

import android.app.Activity;
import android.os.Bundle;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Color;
import android.view.MotionEvent;
import android.view.View;

public class MainActivity extends Activity {
    static { System.loadLibrary("cpusim"); }
    private long handle;
    private SimView view;
    private boolean running = false;
    private long lastFrame;
    private native static long nativeCreate();
    private native static void nativeDestroy(long p);
    private native static void nativeStep(long p);
    private native static void nativeReverse(long p);
    private native static void nativeReset(long p);
    private native static void nativeToggleInput(long p, int index);
    private native static int nativeGateCount(long p);
    private native static int nativeGateType(long p,int i);
    private native static int nativeGateX(long p,int i);
    private native static int nativeGateY(long p,int i);
    private native static int nativeGateValue(long p,int i);
    private native static long nativeTicks(long p);

    @Override public void onCreate(Bundle b) {
        super.onCreate(b); handle=nativeCreate(); view=new SimView(); setContentView(view);
    }
    @Override protected void onDestroy(){ if(handle!=0)nativeDestroy(handle); handle=0; super.onDestroy(); }
    @Override protected void onPause(){ running=false; super.onPause(); }
    private final class SimView extends View {
        private final Paint p=new Paint(3);
        private long frames, start=System.nanoTime();
        SimView(){super(MainActivity.this);setFocusable(true);}
        void text(Canvas c,String s,float x,float y,int size,int color){p.setColor(color);p.setTextSize(size);c.drawText(s,x,y,p);}
        @Override protected void onDraw(Canvas c){
            super.onDraw(c); c.drawColor(Color.rgb(17,23,34));
            float sx=getWidth()/480f, sy=getHeight()/272f; c.save(); c.scale(sx,sy);
            p.setColor(Color.rgb(31,42,58)); for(int x=0;x<480;x+=20)for(int y=0;y<272;y+=20)c.drawCircle(x,y,1,p);
            text(c,"CPUSim  |  2D logic lab",14,24,16,Color.WHITE);
            text(c,"TICK "+nativeTicks(handle)+"   "+(running?"RUNNING":"PAUSED")+"   SPS "+(frames*1000000000L/Math.max(1,System.nanoTime()-start)),14,46,11,Color.rgb(120,210,255));
            // Connections for the sample circuit.
            p.setStrokeWidth(3);p.setColor(Color.rgb(90,180,210));
            c.drawLine(80,90,150,140,p);c.drawLine(80,190,150,140,p);c.drawLine(230,140,310,140,p);
            for(int i=0;i<nativeGateCount(handle);i++){
                int type=nativeGateType(handle,i),x=nativeGateX(handle,i),y=nativeGateY(handle,i),v=nativeGateValue(handle,i);
                p.setColor(v==1?Color.rgb(38,160,110):Color.rgb(55,70,92));c.drawRoundRect(x-34,y-20,x+34,y+20,7,7,p);
                p.setColor(Color.WHITE);p.setTextSize(12);String label=type==0?(i==0?"A":"B"):type==1?"OUT":"AND";
                c.drawText(label,x-18,y+4,p);p.setColor(v==1?Color.GREEN:Color.LTGRAY);c.drawCircle(x+27,y-13,4,p);
            }
            String[] buttons={"A","B","STEP","REV","RUN","RESET"};
            for(int i=0;i<buttons.length;i++){int x=14+i*77;p.setColor(Color.rgb(42,58,78));c.drawRoundRect(x,226,x+68,260,6,6,p);text(c,buttons[i],x+20,248,12,Color.WHITE);}
            c.restore();
            if(running){long now=System.nanoTime();if(now-lastFrame>100000000L){nativeStep(handle);frames++;lastFrame=now;}postInvalidateDelayed(16);}
        }
        @Override public boolean onTouchEvent(MotionEvent e){
            if(e.getAction()!=MotionEvent.ACTION_UP)return true;
            float x=e.getX()*480f/getWidth(),y=e.getY()*272f/getHeight();
            if(y>220){int b=(int)(x/77);switch(b){case 0:nativeToggleInput(handle,0);break;case 1:nativeToggleInput(handle,1);break;case 2:nativeStep(handle);break;case 3:nativeReverse(handle);break;case 4:running=!running;break;case 5:running=false;nativeReset(handle);break;}}
            invalidate();return true;
        }
    }
}
