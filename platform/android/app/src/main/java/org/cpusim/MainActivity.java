package org.cpusim;

import android.app.Activity;
import android.os.Bundle;
import android.os.Debug;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Color;
import android.view.MotionEvent;
import android.view.KeyEvent;
import android.view.View;
import android.widget.PopupMenu;
import android.app.AlertDialog;
import android.widget.Toast;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import androidx.core.content.FileProvider;
import org.json.JSONObject;
import org.json.JSONArray;
import java.io.*;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;


public class MainActivity extends Activity {
    // Mirrors core/ui_theme.h; shared visual values are available to every view.
    private static final int UI_CANVAS=Color.rgb(17,24,32), UI_GRID=Color.rgb(29,39,50);
    private static final int UI_PANEL=Color.rgb(32,40,51), UI_TEXT=Color.rgb(225,233,242);
    private static final int UI_MUTED=Color.rgb(125,145,165), UI_HIGH=Color.rgb(65,220,145);
    private static final int UI_LOW=Color.rgb(83,105,125), UI_UP=Color.rgb(65,170,255);
    private static final int UI_DOWN=Color.rgb(255,145,55), UI_ORIGIN=Color.rgb(235,70,220);
    private static final int UI_SELECT=Color.rgb(255,215,75), UI_INPUT=Color.rgb(55,165,235);
    private static final int UI_OUTPUT=Color.rgb(245,165,55);
    private static final int GATE_HALF_W=36,GATE_HALF_H=12,GRID_SPACING=24,PIN_RADIUS=6;
    static { System.loadLibrary("cpusim"); }
    private long handle;
    private int pendingChipEditInstance=-1;
    private SimView view;
    private static final float SIM_MEMORY_BUDGET_MIB=24f;
    private boolean running = false;
    private boolean profilingEnabled = false;
    private boolean installPromptPending = false;
    private long lastFrame;
    private native static long nativeCreate();
    private native static int[] nativeWireRoutes(long p);
    private native static void nativeDestroy(long p);
    private native static void nativeInputPointer(long p,int type,int pointer,int x,int y,long timestamp);
    private native static void nativeInputKey(long p,int type,int key,long timestamp);
    private native static void nativeInputFocus(long p,int focused,long timestamp);
    private native static void nativeInputGesture(long p,int gesture,int contacts,int x,int y,int dx,int dy,float scale,float rotation,long timestamp);
    private native static long nativeCoreMemoryBytes(long p);
    private native static long nativeCoreMemoryLimitBytes(long p);
    private native static long nativeCoreMemoryLimitRejections(long p);

    private native static void nativeStep(long p);
    private native static void nativeReverse(long p);
    private native static void nativeReset(long p);
    private native static void nativeToggleInput(long p, int index);
    private native static int nativeInputMode(long p,int gate);
    private native static int nativeSetInputMode(long p,int gate,int mode);
    private native static int nativeActivateGateInput(long p,int gate);
    private native static void nativeSetGateInput(long p,int gate,int value);
    private native static String nativeOptimizerReport(long p);
    private native static void nativeSetOptimizationLevel(long p,int level);
    private native static int nativeOptimizationLevel(long p);
    private native static String nativeBenchmarkReport(long p);
    private native static void nativeSetProfiling(long p,int enabled);
    private native static void nativeResetProfile(long p);
    private native static String nativeProfileReport(long p);
    private native static int nativeGateCount(long p);
    private native static int nativeGateType(long p,int i);
    private native static int nativeGateX(long p,int i);
    private native static int nativeGateY(long p,int i);
    private native static int nativeGateValue(long p,int i);
    private native static int nativeGateInputA(long p,int i);
    private native static int nativeGateInputB(long p,int i);
    private native static int nativeWireCount(long p);
    private native static int nativeWireFrom(long p,int i);
    private native static int nativeWireTo(long p,int i);
    private native static int nativeWirePin(long p,int i);
    private native static int nativeTraceGateFlags(long p,int root,int gate);
    private native static int[] nativeTraceSnapshot(long p,int root);
    private native static int[] nativeTraceWireSnapshot(long p,int wire);
    private native static int nativeTraceWireFlags(long p,int root,int wire);
    private native static int nativeRemoveGate(long p,int i);
    private native static String nativeGateName(long p,int i);
    private native static void nativeSetGateName(long p,int i,String name);
    private native static int[] nativeCreateChipFromSelection(long p,int[] ids,int x,int y,String name);
    private native static int nativeGateInstance(long p,int gate);
    private native static int nativeChipInputCount(long p,int instance);
    private native static int nativeChipInputSource(long p,int instance,int pin);
    private native static int nativeSetChipInputSource(long p,int instance,int pin,int source);
    private native static int nativeUpdateChipFromSelection(long p,int instance,int[] ids);
    private native static int[] nativeDuplicateChipInstance(long p,int instance,int x,int y,String name);
    private native static int nativeCreateGroup(long p,int[] ids,String name);
    private native static int nativeUngroup(long p,int group);
    private native static int nativeGateGroup(long p,int gate);
    private native static int nativeGroupCount(long p);
    private native static int nativeGroupActive(long p,int group);
    private native static int nativeGroupBounds(long p,int group,int[] bounds);
    private native static String nativeGroupName(long p,int group);
    private native static void nativeSetGateValue(long p,int i,int value);
    private native static void nativeMoveGate(long p,int i,int x,int y);
    private native static int nativeAddGate(long p,int type,int x,int y);
    private native static int nativeConnect(long p,int from,int to,int pin);
    private native static long nativeTicks(long p);
    private native static int nativeRenderSnapshot(long p,int[] output,int traceRoot,int traceWire);
    private native static void nativeSetBreakpoint(long p,int gate,int enabled);
    private native static int nativeIsBreakpoint(long p,int gate);
    private native static void nativeSetWatchpoint(long p,int gate,int enabled,int value);
    private native static int nativeIsWatchpoint(long p,int gate);
    private native static int nativeStopReason(long p);
    private native static int nativeStopGate(long p);
    private native static int nativeSave(long p,String path);
    private native static int nativeLoad(long p,String path);
    private native static int nativeHelpCount();
    private native static String nativeHelpTitle(int index);
    private native static String nativeHelpSummary(int index);
    private native static String nativeHelpDetails(int index);
    private native static String nativeHelpAndroid(int index);
    private native static String nativeHelpPsp(int index);


    @Override public void onCreate(Bundle b) {
        super.onCreate(b); handle=nativeCreate(); view=new SimView(); setContentView(view); if(BuildConfig.UPDATE_INSTALL_ENABLED) checkForUpdate();
    }

    private void checkForUpdate() {
        new Thread(() -> {
            try {
                JSONObject release=getJson("https://api.github.com/repos/mgood7124/cpusim/releases/latest");
                JSONArray assets=release.getJSONArray("assets"); String manifestUrl=null;
                for(int i=0;i<assets.length();i++){JSONObject a=assets.getJSONObject(i);if("update-manifest.json".equals(a.getString("name")))manifestUrl=a.getString("browser_download_url");}
                if(manifestUrl==null)return;
                JSONObject manifest=getJson(manifestUrl); String commit=manifest.optString("commit","");
                if(commit.length()==0 || commit.equals(BuildConfig.GIT_COMMIT))return;
                String apk=manifest.getJSONObject("assets").optString("android","");
                String sha=manifest.getJSONObject("sha256").optString("android","");
                String page=manifest.optString("release","https://github.com/mgood7124/cpusim/releases/latest");
                String notes=manifest.optString("notes","");
                if(!apk.startsWith("https://github.com/mgood7124/cpusim/releases/download/") || !page.startsWith("https://github.com/mgood7124/cpusim/releases/") || sha.length()!=64)return;
                String summary=notes.isEmpty()?"Release notes are available on the GitHub release page.":notes;
                if(summary.length()>6000)summary=summary.substring(0,6000)+"\n\n(Release notes truncated.)";
                final String releaseSummary=summary;
                runOnUiThread(() -> new AlertDialog.Builder(MainActivity.this).setTitle("CPUSim update available")
                    .setMessage("Publisher: mgood7124/cpusim\nBuild: "+commit.substring(0,7)+"\n\nWhat’s new\n\n"+releaseSummary+"\n\nSHA-256 is checked against the manifest hosted in the same release. This detects corruption, but is not independent proof of publisher identity or build authenticity.")
                    .setNegativeButton("Later",null).setPositiveButton("Update",(d,w)->downloadAndInstall(apk,sha,page)).show());
            } catch(Exception ignored) { }
        }).start();
    }
    private JSONObject getJson(String address) throws Exception {
        HttpURLConnection c=(HttpURLConnection)new URL(address).openConnection();
        c.setConnectTimeout(8000);c.setReadTimeout(10000);c.setRequestProperty("Accept","application/vnd.github+json");
        try { ByteArrayOutputStream b=new ByteArrayOutputStream();InputStream in=c.getInputStream();byte[] buf=new byte[4096];int n;while((n=in.read(buf))>0)b.write(buf,0,n);in.close();return new JSONObject(b.toString("UTF-8")); }
        finally { c.disconnect(); }
    }
    private void downloadAndInstall(String address,String expectedSha,String releasePage) {
        new Thread(() -> {
            try {
                HttpURLConnection c=(HttpURLConnection)new URL(address).openConnection();c.setConnectTimeout(10000);c.setReadTimeout(30000);
                File apk=new File(getCacheDir(),"cpusim-update.apk");
                try(InputStream in=c.getInputStream();FileOutputStream out=new FileOutputStream(apk)){byte[] buf=new byte[8192];int n;while((n=in.read(buf))>0)out.write(buf,0,n);}finally{c.disconnect();}
                MessageDigest md=MessageDigest.getInstance("SHA-256");
                try(InputStream in=new FileInputStream(apk)){byte[] buf=new byte[8192];int n;while((n=in.read(buf))>0)md.update(buf,0,n);}
                StringBuilder actual=new StringBuilder();for(byte v:md.digest())actual.append(String.format("%02x",v&255));
                if(!actual.toString().equalsIgnoreCase(expectedSha))throw new SecurityException("APK checksum mismatch");
                runOnUiThread(() -> installApk(apk));
            } catch(Exception ex) { runOnUiThread(() -> new AlertDialog.Builder(MainActivity.this).setTitle("Update failed")
                .setMessage(ex.getMessage()==null?"Could not download update":ex.getMessage())
                .setPositiveButton("Open releases",(d,w)->startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(releasePage))))
                .setNegativeButton("Close",null).show()); }
        }).start();
    }
    private void installApk(File apk) {
        if(Build.VERSION.SDK_INT>=26 && !getPackageManager().canRequestPackageInstalls()) {
            installPromptPending=true;
            startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,Uri.parse("package:"+getPackageName())));return;
        }
        Uri uri=FileProvider.getUriForFile(this,"org.cpusim.fileprovider",apk);
        Intent i=new Intent(Intent.ACTION_VIEW);i.setDataAndType(uri,"application/vnd.android.package-archive");
        i.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION|Intent.FLAG_ACTIVITY_NEW_TASK);startActivity(i);
    }

    @Override protected void onResume(){
        super.onResume();
        if(handle!=0)nativeInputFocus(handle,1,android.os.SystemClock.uptimeMillis());
        File pending=new File(getCacheDir(),"cpusim-update.apk");
        if(installPromptPending && pending.exists() && (Build.VERSION.SDK_INT<26 || getPackageManager().canRequestPackageInstalls())){
            installPromptPending=false;installApk(pending);
        }
    }
    private File projectFile(){return new File(getFilesDir(),"current-project.csim");}
    private void saveProject(){
        boolean ok=nativeSave(handle,projectFile().getAbsolutePath())!=0;
        Toast.makeText(this,ok?"Circuit saved":"Could not save circuit",Toast.LENGTH_SHORT).show();
    }
    private void loadProject(){
        running=false;
        long rejectedBefore=nativeCoreMemoryLimitRejections(handle);
        boolean ok=nativeLoad(handle,projectFile().getAbsolutePath())!=0;
        long rejectedAfter=nativeCoreMemoryLimitRejections(handle);
        if(ok && view!=null)view.clearSelection();
        String message=ok?"Circuit loaded":(rejectedAfter>rejectedBefore?"Memory limit reached: project was not loaded; current circuit is unchanged":"No saved project or invalid file");
        Toast.makeText(this,message,Toast.LENGTH_LONG).show();
        if(view!=null)view.invalidate();
    }

    @Override protected void onDestroy(){ if(handle!=0)nativeDestroy(handle); handle=0; super.onDestroy(); }
    @Override protected void onPause(){ running=false;if(handle!=0)nativeInputFocus(handle,0,android.os.SystemClock.uptimeMillis());super.onPause(); }
    private final class SimView extends View {
        private final Paint p=new Paint(3);
        // Reused packed frame storage avoids allocating a Java array on every draw.
        private final int[] renderFrame=new int[7+256*8+512*3+32*31+256+512];
        private int dragGate=-1,selectedSource=-1,traceRoot=-1,selectedWire=-1,selectedWireFrom=-1,selectedWireTo=-1,selectedWirePin=-1;
        private boolean[] selected=new boolean[256];
        private boolean areaSelecting=false,areaDragging=false;
        private float areaX,areaY,areaNowX,areaNowY;
        private int[] clipType=new int[256],clipMode=new int[256],clipX=new int[256],clipY=new int[256],clipValue=new int[256],clipFrom=new int[512],clipTo=new int[512],clipPin=new int[512],clipBreak=new int[256],clipWatch=new int[256];
        private String[] clipName=new String[256];
        private int clipGates=0,clipWires=0;
        private int cursorX=200,cursorY=140;
        private boolean placementValid=true;
        private float downX,downY;
        private boolean dragMoved=false, panning=false;
        private float panX=0,panY=0,zoom=1f,lastTouchX,lastTouchY,pinchDistance,pinchZoom;
        private long lastFrame,spsWindow=System.nanoTime(),spsTicks,measuredSps;
        SimView(){super(MainActivity.this);setFocusable(true);}
        void clearSelection(){selectedSource=-1;java.util.Arrays.fill(selected,false);}

        private boolean canPlace(int x,int y){
            if(nativeGateCount(handle)>=256)return false;
            for(int i=0;i<nativeGateCount(handle);i++){
                int gx=nativeGateX(handle,i),gy=nativeGateY(handle,i);
                if(x<gx+34&&x+34>gx&&y<gy+24&&y+24>gy)return false;
            }
            return true;
        }
        private void moveCursor(int dx,int dy){cursorX+=dx*20;cursorY+=dy*20;invalidate();}
        private void moveSelectionOrCursor(int dx,int dy){
            if(selectedSource>=0&&selectedSource<nativeGateCount(handle))selected[selectedSource]=true;
            if(selectedSource>=0&&selectedSource<nativeGateCount(handle)){
                int ox=nativeGateX(handle,selectedSource),oy=nativeGateY(handle,selectedSource);boolean ok=true;
                for(int i=0;i<nativeGateCount(handle);i++)if(selected[i]){
                    int nx=nativeGateX(handle,i)+dx*20,ny=nativeGateY(handle,i)+dy*20;
                    for(int j=0;j<nativeGateCount(handle);j++)if(!selected[j]){
                        int gx=nativeGateX(handle,j),gy=nativeGateY(handle,j);
                        if(nx<gx+34&&nx+34>gx&&ny<gy+24&&ny+24>gy)ok=false;
                    }
                }
                if(ok)for(int i=0;i<nativeGateCount(handle);i++)if(selected[i])nativeMoveGate(handle,i,nativeGateX(handle,i)+dx*20,nativeGateY(handle,i)+dy*20);
                cursorX=ox+dx*20;cursorY=oy+dy*20;
            }else moveCursor(dx,dy);
            invalidate();
        }
        private boolean canMoveGate(int moving,int x,int y){
            for(int i=0;i<nativeGateCount(handle);i++)if(i!=moving){
                int gx=nativeGateX(handle,i),gy=nativeGateY(handle,i);
                if(x<gx+34&&x+34>gx&&y<gy+24&&y+24>gy)return false;
            }
            return true;
        }
        private int gateAtCursor(){
            for(int i=0;i<nativeGateCount(handle);i++){
                int gx=nativeGateX(handle,i),gy=nativeGateY(handle,i);
                if(cursorX>=gx-34&&cursorX<gx+34&&cursorY>=gy-20&&cursorY<gy+20)return i;
            }
            return -1;
        }
        private void selectGateAtCursor(){
            clearSelection();selectedSource=gateAtCursor();
            if(selectedSource>=0){selected[selectedSource]=true;cursorX=nativeGateX(handle,selectedSource);cursorY=nativeGateY(handle,selectedSource);}
            invalidate();
        }
        private void copySelection(){
            clipGates=clipWires=0;int[] map=new int[256];java.util.Arrays.fill(map,-1);int minX=Integer.MAX_VALUE,minY=Integer.MAX_VALUE;
            for(int i=0;i<nativeGateCount(handle);i++)if(selected[i]){map[i]=clipGates++;minX=Math.min(minX,nativeGateX(handle,i));minY=Math.min(minY,nativeGateY(handle,i));}
            if(clipGates==0&&selectedSource>=0){selected[selectedSource]=true;copySelection();return;}
            for(int i=0;i<nativeGateCount(handle);i++)if(map[i]>=0){int k=map[i];clipType[k]=nativeGateType(handle,i);clipMode[k]=clipType[k]==0?nativeInputMode(handle,i):0;clipX[k]=nativeGateX(handle,i)-minX;clipY[k]=nativeGateY(handle,i)-minY;clipValue[k]=nativeGateValue(handle,i);clipName[k]=nativeGateName(handle,i);clipBreak[k]=nativeIsBreakpoint(handle,i);clipWatch[k]=nativeIsWatchpoint(handle,i);}
            for(int i=0;i<nativeWireCount(handle);i++){int a=nativeWireFrom(handle,i),b=nativeWireTo(handle,i);if(a>=0&&b>=0&&map[a]>=0&&map[b]>=0){clipFrom[clipWires]=map[a];clipTo[clipWires]=map[b];clipPin[clipWires++]=nativeWirePin(handle,i);}}
            Toast.makeText(MainActivity.this,clipGates+" gate(s) copied",Toast.LENGTH_SHORT).show();
        }
        private void removeSelection(){for(int i=nativeGateCount(handle)-1;i>=0;i--)if(selected[i])nativeRemoveGate(handle,i);clearSelection();invalidate();}
        private void pasteClipboard(){
            if(clipGates==0){Toast.makeText(MainActivity.this,"Clipboard is empty",Toast.LENGTH_SHORT).show();return;}
            int[] map=new int[256];int ox=cursorX,oy=cursorY;
            if(nativeGateCount(handle)+clipGates>256){Toast.makeText(MainActivity.this,"Paste blocked: gate capacity",Toast.LENGTH_SHORT).show();return;}
            for(int i=0;i<clipGates;i++)if(!canPlace(ox+clipX[i],oy+clipY[i])){Toast.makeText(MainActivity.this,"Paste blocked: overlap or capacity",Toast.LENGTH_SHORT).show();return;}
            clearSelection();
            for(int i=0;i<clipGates;i++){map[i]=nativeAddGate(handle,clipType[i],ox+clipX[i],oy+clipY[i]);if(map[i]<0)return;nativeSetGateValue(handle,map[i],clipValue[i]);if(clipType[i]==0)nativeSetInputMode(handle,map[i],clipMode[i]);nativeSetGateName(handle,map[i],clipName[i]);nativeSetBreakpoint(handle,map[i],clipBreak[i]);nativeSetWatchpoint(handle,map[i],clipWatch[i],clipValue[i]);selected[map[i]]=true;selectedSource=map[i];}
            for(int i=0;i<clipWires;i++)nativeConnect(handle,map[clipFrom[i]],map[clipTo[i]],clipPin[i]);
            cursorX+=60;cursorY+=60;invalidate();
        }
        private void selectArea(float ax,float ay,float bx,float by){
            float l=Math.min(ax,bx),r=Math.max(ax,bx),t=Math.min(ay,by),b=Math.max(ay,by);clearSelection();
            for(int i=0;i<nativeGateCount(handle);i++){int gx=nativeGateX(handle,i),gy=nativeGateY(handle,i);if(gx-34>=l&&gx+34<=r&&gy-20>=t&&gy+20<=b){selected[i]=true;selectedSource=i;}}
            areaSelecting=false;areaDragging=false;invalidate();
        }
        private void showHelpEntry(int index) {
        String[] sections=nativeHelpDetails(index).split("\\n\\n");
        android.widget.LinearLayout content=new android.widget.LinearLayout(MainActivity.this);
        content.setOrientation(android.widget.LinearLayout.VERTICAL);
        content.setPadding(20,8,20,8);
        android.widget.ScrollView scroll=new android.widget.ScrollView(MainActivity.this);
        for(String section:sections){
            int split=section.indexOf('\n');
            String heading=split>=0?section.substring(0,split):section;
            String detail=split>=0?section.substring(split+1):"";
            android.widget.TextView title=new android.widget.TextView(MainActivity.this);
            title.setText(heading+"  ▾");title.setTextSize(16);title.setTypeface(null,android.graphics.Typeface.BOLD);
            title.setPadding(0,14,0,8);
            android.widget.TextView body=new android.widget.TextView(MainActivity.this);
            body.setText(detail);body.setTextSize(14);body.setPadding(8,0,4,10);
            body.setVisibility(android.view.View.GONE);
            title.setOnClickListener(v->{boolean open=body.getVisibility()!=android.view.View.VISIBLE;body.setVisibility(open?android.view.View.VISIBLE:android.view.View.GONE);title.setText(heading+(open?"  ▴":"  ▾"));});
            content.addView(title);content.addView(body);
        }
        android.widget.TextView availability=new android.widget.TextView(MainActivity.this);
        availability.setText("DEVICE AVAILABILITY\nAndroid: "+nativeHelpAndroid(index)+"\nPSP: "+nativeHelpPsp(index));
        availability.setTextSize(14);availability.setPadding(0,18,0,12);content.addView(availability);
        scroll.addView(content);
        new AlertDialog.Builder(MainActivity.this).setTitle(nativeHelpTitle(index))
            .setView(scroll).setPositiveButton("Close",null).show();
    }
    private void appendHelpRows(android.widget.LinearLayout content,int count,String query) {
        content.removeAllViews();
        String needle=query==null?"":query.trim().toLowerCase(java.util.Locale.ROOT);
        int matches=0;
        for(int i=0;i<count;i++){
            String titleText=nativeHelpTitle(i), summaryText=nativeHelpSummary(i);
            String haystack=(titleText+" "+summaryText+" "+nativeHelpDetails(i)+" "+
                nativeHelpAndroid(i)+" "+nativeHelpPsp(i)).toLowerCase(java.util.Locale.ROOT);
            if(!needle.isEmpty()&&!haystack.contains(needle))continue;
            matches++;
            final int topic=i;
            android.widget.LinearLayout row=new android.widget.LinearLayout(MainActivity.this);
            row.setOrientation(android.widget.LinearLayout.VERTICAL);row.setPadding(4,12,4,12);
            android.widget.TextView title=new android.widget.TextView(MainActivity.this);
            title.setText(titleText);title.setTextSize(16);title.setTypeface(null,android.graphics.Typeface.BOLD);
            android.widget.TextView summary=new android.widget.TextView(MainActivity.this);
            summary.setText(summaryText);summary.setTextSize(13);
            android.widget.Button more=new android.widget.Button(MainActivity.this);
            more.setText("More info");more.setOnClickListener(v->showHelpEntry(topic));
            row.addView(title);row.addView(summary);row.addView(more);content.addView(row);
            android.view.View divider=new android.view.View(MainActivity.this);
            divider.setBackgroundColor(Color.rgb(90,100,115));
            content.addView(divider,new android.widget.LinearLayout.LayoutParams(-1,1));
        }
        if(matches==0){
            android.widget.TextView empty=new android.widget.TextView(MainActivity.this);
            empty.setText("No help topics match this search. Try a gate name, action, or keyword.");
            empty.setTextSize(14);empty.setPadding(8,20,8,20);content.addView(empty);
        }
    }
    private void showHelpCatalog() {
        int count=nativeHelpCount();
        android.widget.LinearLayout root=new android.widget.LinearLayout(MainActivity.this);
        root.setOrientation(android.widget.LinearLayout.VERTICAL);root.setPadding(16,8,16,8);
        android.widget.EditText search=new android.widget.EditText(MainActivity.this);
        search.setSingleLine(true);search.setHint("Search help topics, actions, gates, or details");
        root.addView(search,new android.widget.LinearLayout.LayoutParams(-1,-2));
        android.widget.ScrollView scroll=new android.widget.ScrollView(MainActivity.this);
        android.widget.LinearLayout content=new android.widget.LinearLayout(MainActivity.this);
        content.setOrientation(android.widget.LinearLayout.VERTICAL);
        scroll.addView(content);
        root.addView(scroll,new android.widget.LinearLayout.LayoutParams(-1,0,1));
        appendHelpRows(content,count,"");
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){appendHelpRows(content,nativeHelpCount(),s.toString());}
            public void afterTextChanged(android.text.Editable e){}
        });
        new AlertDialog.Builder(MainActivity.this).setTitle("CPUSim help and feature information")
            .setView(root).setPositiveButton("Close",null).show();
    }
    private void showGridContextMenu(){
            PopupMenu menu=new PopupMenu(MainActivity.this,this);
            android.view.Menu root=menu.getMenu();
            android.view.SubMenu edit=root.addSubMenu("Edit circuit");
            edit.add("Select gate at cursor — Select the gate beneath the placement cursor.").setOnMenuItemClickListener(item->{selectGateAtCursor();return true;});
            edit.add("Clear selection — Deselect all gates.").setOnMenuItemClickListener(item->{clearSelection();invalidate();return true;});
            edit.add("Trace selected gate — Highlight upstream sources and downstream consumers; choose again to clear.").setOnMenuItemClickListener(item->{if(selectedSource<0)Toast.makeText(MainActivity.this,"Select a gate to trace",Toast.LENGTH_SHORT).show();else{selectedWire=-1;selectedWireFrom=selectedWireTo=selectedWirePin=-1;traceRoot=traceRoot==selectedSource?-1:selectedSource;Toast.makeText(MainActivity.this,traceRoot<0?"Trace cleared":"Tracing "+nativeGateName(handle,traceRoot),Toast.LENGTH_SHORT).show();}invalidate();return true;});
            edit.add("Trace selected wire path — Tap a wire, then trace its source-to-destination path.").setOnMenuItemClickListener(item->{if(selectedWire<0)Toast.makeText(MainActivity.this,"Tap a wire first",Toast.LENGTH_SHORT).show();else{traceRoot=-1;Toast.makeText(MainActivity.this,"Tracing wire "+selectedWire,Toast.LENGTH_SHORT).show();}invalidate();return true;});
            edit.add("Select area — Drag a rectangle around gates to select them.").setOnMenuItemClickListener(item->{areaSelecting=true;Toast.makeText(MainActivity.this,"Drag across the workspace to select gates",Toast.LENGTH_SHORT).show();return true;});
            edit.add("Copy selection — Copy selected gates and internal wires.").setOnMenuItemClickListener(item->{copySelection();return true;});
            edit.add("Cut selection — Copy, then remove selected gates.").setOnMenuItemClickListener(item->{copySelection();removeSelection();return true;});
            edit.add("Paste — Place a copy of the clipboard at the cursor.").setOnMenuItemClickListener(item->{pasteClipboard();return true;});
            edit.add("Group selected gates — Organize selected gates in a visual container.").setOnMenuItemClickListener(item->{
                int count=0;for(int i=0;i<selected.length;i++)if(selected[i])count++;
                if(count==0){Toast.makeText(MainActivity.this,"Select gates first",Toast.LENGTH_SHORT).show();return true;}
                final int[] ids=new int[count];int k=0;for(int i=0;i<selected.length;i++)if(selected[i])ids[k++]=i;
                final android.widget.EditText input=new android.widget.EditText(MainActivity.this);input.setSingleLine(true);input.setText("CHIP");
                new AlertDialog.Builder(MainActivity.this).setTitle("Create gate group").setMessage("This creates a visual group only. It does not create a reusable chip definition or change simulation logic.").setView(input)
                    .setNegativeButton("Cancel",null).setPositiveButton("Create",(d,w)->{int id=nativeCreateGroup(handle,ids,input.getText().toString());Toast.makeText(MainActivity.this,id>=0?"Gate group created":"Selection must share one parent container",Toast.LENGTH_SHORT).show();invalidate();}).show();
                return true;
            });
            edit.add("Create reusable chip from selection — Build a shared immutable combinational definition and place its first instance at the cursor; the selected source gates remain editable. Select INPUT and OUTPUT interface gates, keep dependencies in gate order, and include all required child-chip input sources.").setOnMenuItemClickListener(item->{
                int count=0;for(boolean v:selected)if(v)count++;
                if(count==0){Toast.makeText(MainActivity.this,"Select a complete circuit region first",Toast.LENGTH_SHORT).show();return true;}
                final int[] ids=new int[count];int k=0;for(int i=0;i<selected.length;i++)if(selected[i])ids[k++]=i;
                final android.widget.EditText input=new android.widget.EditText(MainActivity.this);input.setSingleLine(true);input.setText("CHIP");
                new AlertDialog.Builder(MainActivity.this).setTitle("Create reusable chip").setMessage("Selected INPUT gates become ordered input pins; selected OUTPUT gates become ordered output pins. Every logic dependency must be selected and precede its consumer. CLOCK and feedback are not supported. Existing reusable chips are flattened into the new definition. The original circuit is retained.").setView(input)
                    .setNegativeButton("Cancel",null).setPositiveButton("Create",(d,w)->{
                        long rejectedBefore=nativeCoreMemoryLimitRejections(handle);
                        int[] outputs=nativeCreateChipFromSelection(handle,ids,cursorX,cursorY,input.getText().toString());
                        long rejectedAfter=nativeCoreMemoryLimitRejections(handle);
                        if(outputs==null)Toast.makeText(MainActivity.this,rejectedAfter>rejectedBefore?"Memory limit reached: chip was not created":"Could not create chip: check interface gates, dependency order and capacity",Toast.LENGTH_LONG).show();
                        else{clearSelection();for(int id:outputs)if(id>=0&&id<selected.length){selected[id]=true;selectedSource=id;}Toast.makeText(MainActivity.this,"Reusable chip instance created ("+outputs.length+" output pin(s))",Toast.LENGTH_SHORT).show();}
                        invalidate();
                    }).show();return true;
            });
            edit.add("Replace selected chip definition from selection — Copy-on-edit changes this instance only.").setOnMenuItemClickListener(item->{
                if(pendingChipEditInstance<0){
                    int iid=selectedSource>=0?nativeGateInstance(handle,selectedSource):-1;
                    if(iid<0){Toast.makeText(MainActivity.this,"First select an existing chip output proxy",Toast.LENGTH_SHORT).show();return true;}
                    pendingChipEditInstance=iid;
                    Toast.makeText(MainActivity.this,"Now select the replacement INPUT/logic/OUTPUT region, then choose Replace chip definition again",Toast.LENGTH_LONG).show();return true;
                }
                int count=0;for(int i=0;i<selected.length;i++)if(selected[i])count++;
                if(count==0){Toast.makeText(MainActivity.this,"Select the replacement region first",Toast.LENGTH_SHORT).show();return true;}
                final int[] ids=new int[count];int k=0;for(int i=0;i<selected.length;i++)if(selected[i])ids[k++]=i;
                int iid=pendingChipEditInstance;pendingChipEditInstance=-1;
                long rejectedBefore=nativeCoreMemoryLimitRejections(handle);
                boolean ok=nativeUpdateChipFromSelection(handle,iid,ids)!=0;
                long rejectedAfter=nativeCoreMemoryLimitRejections(handle);
                Toast.makeText(MainActivity.this,ok?"This instance now uses the replacement definition":(rejectedAfter>rejectedBefore?"Memory limit reached: chip definition was not changed":"Replacement rejected: match ordered pin counts, gate order and dependencies"),Toast.LENGTH_LONG).show();invalidate();return true;
            });
            edit.add("Remap reusable chip input — Select one chip output proxy and a source gate; choose which input pin to reconnect.").setOnMenuItemClickListener(item->{
                int proxy=-1;
                for(int i=0;i<selected.length;i++)if(selected[i]&&nativeGateType(handle,i)==9){proxy=i;break;}
                int source=selectedSource;
                if(proxy<0||source<0||source>=selected.length||!selected[source]||source==proxy||(nativeGateType(handle,source)==9&&nativeGateInstance(handle,source)==nativeGateInstance(handle,proxy))){
                    Toast.makeText(MainActivity.this,"Select a chip output proxy and a different source gate (last selected)",Toast.LENGTH_LONG).show();return true;
                }
                int iid=nativeGateInstance(handle,proxy),pins=nativeChipInputCount(handle,iid);
                if(pins<=0){Toast.makeText(MainActivity.this,"Chip has no remappable input pins",Toast.LENGTH_SHORT).show();return true;}
                String[] choices=new String[pins];
                for(int pin=0;pin<pins;pin++)choices[pin]="Input "+(pin+1)+" (currently gate "+nativeChipInputSource(handle,iid,pin)+")";
                final int chosenSource=source,chosenInstance=iid;
                new AlertDialog.Builder(MainActivity.this).setTitle("Reconnect chip input").setItems(choices,(dialog,which)->{
                    boolean ok=nativeSetChipInputSource(handle,chosenInstance,which,chosenSource)!=0;
                    Toast.makeText(MainActivity.this,ok?"Chip input "+(which+1)+" reconnected":"Input remapping rejected",Toast.LENGTH_SHORT).show();invalidate();
                }).setNegativeButton("Cancel",null).show();
                return true;
            });
            edit.add("Duplicate selected chip instance — Reuse the same immutable definition and input bindings at the cursor.").setOnMenuItemClickListener(item->{
                int iid=selectedSource>=0?nativeGateInstance(handle,selectedSource):-1;
                if(iid<0){Toast.makeText(MainActivity.this,"Select an output proxy of a reusable chip first",Toast.LENGTH_SHORT).show();return true;}
                long rejectedBefore=nativeCoreMemoryLimitRejections(handle);
                int[] outputs=nativeDuplicateChipInstance(handle,iid,cursorX,cursorY,"CHIP");
                long rejectedAfter=nativeCoreMemoryLimitRejections(handle);
                if(outputs==null)Toast.makeText(MainActivity.this,rejectedAfter>rejectedBefore?"Memory limit reached: chip was not duplicated":"Could not duplicate chip: instance or template capacity reached",Toast.LENGTH_LONG).show();
                else{clearSelection();for(int id:outputs)if(id>=0&&id<selected.length){selected[id]=true;selectedSource=id;}Toast.makeText(MainActivity.this,"Shared chip instance duplicated",Toast.LENGTH_SHORT).show();}
                invalidate();return true;
            });
            edit.add("Ungroup selected group — Remove the visual container without deleting its gates.").setOnMenuItemClickListener(item->{
                int group=selectedSource>=0?nativeGateGroup(handle,selectedSource):-1;
                boolean ok=group>=0&&nativeUngroup(handle,group)!=0;
                Toast.makeText(MainActivity.this,ok?"Chip ungrouped":"Select a gate inside a chip first",Toast.LENGTH_SHORT).show();invalidate();return true;
            });
            edit.add("More info: editing — Selection, connections, grouping and clipboard details").setOnMenuItemClickListener(item->{showHelpEntry(13);return true;});
            android.view.SubMenu add=edit.addSubMenu("Add gate");
            String[] names={"Input","Output","AND","OR","XOR","NOT","NAND","NOR","Clock"};
            for(int type=0;type<names.length;type++){
                final int gateType=type;
                add.add(names[type]+" — "+new String[]{"External signal source.","Expose a signal as an output.","True when both inputs are true.","True when either input is true.","True when inputs differ.","Inverts its input.","Inverts AND.","Inverts OR.","Alternates its signal over time."}[type]).setOnMenuItemClickListener(item->{
                    if(canPlace(cursorX,cursorY)){
                        int id=nativeAddGate(handle,gateType,cursorX,cursorY);
                        if(id>=0){clearSelection();selectedSource=id;selected[id]=true;cursorX+=60;}
                    }else Toast.makeText(MainActivity.this,"Placement blocked",Toast.LENGTH_SHORT).show();
                    invalidate();return true;
                });
            }
            edit.add("Connect to gate at cursor — Wire the selected source to the next free input pin.").setOnMenuItemClickListener(item->{
                int target=gateAtCursor();
                if(selectedSource>=0&&target>=0&&target!=selectedSource){
                    int pin=nativeGateInputA(handle,target)<0?0:(nativeGateInputB(handle,target)<0?1:-1);
                    if(pin>=0&&nativeConnect(handle,selectedSource,target,pin)!=0)
                        Toast.makeText(MainActivity.this,"Connected to input "+(pin+1),Toast.LENGTH_SHORT).show();
                    else Toast.makeText(MainActivity.this,"No free input or connection rejected",Toast.LENGTH_SHORT).show();
                }else Toast.makeText(MainActivity.this,"Select a source and target gate",Toast.LENGTH_SHORT).show();
                invalidate();return true;
            });
            edit.add("Activate selected input — Toggle changes state; Pulse emits one high tick.").setOnMenuItemClickListener(item->{
                if(selectedSource>=0&&selectedSource<nativeGateCount(handle)&&nativeGateType(handle,selectedSource)==0)
                    nativeActivateGateInput(handle,selectedSource);
                invalidate();return true;
            });
            edit.add("Change selected input mode — Switch between Toggle and Pulse.").setOnMenuItemClickListener(item->{
                if(selectedSource>=0&&nativeGateType(handle,selectedSource)==0){int mode=nativeInputMode(handle,selectedSource);nativeSetInputMode(handle,selectedSource,mode==1?0:1);Toast.makeText(MainActivity.this,mode==1?"Input mode: Toggle":"Input mode: Pulse",Toast.LENGTH_SHORT).show();}
                invalidate();return true;
            });
            android.view.SubMenu engine=root.addSubMenu("Engine Configuration");
            engine.add("Optimization level: "+(nativeOptimizationLevel(handle)==2?"Advanced":"Minimal")+" — Select the cached execution-plan strategy.").setOnMenuItemClickListener(item->{int next=nativeOptimizationLevel(handle)==2?1:2;nativeSetOptimizationLevel(handle,next);Toast.makeText(MainActivity.this,next==2?"Advanced optimization enabled":"Minimal optimization enabled",Toast.LENGTH_SHORT).show();return true;});
            engine.add("Optimization details — What the modes do and when to use them.").setOnMenuItemClickListener(item->{showHelpEntry(5);return true;});
            android.view.SubMenu debug=root.addSubMenu("Debugger");
            debug.add("Toggle breakpoint — Pause simulation when this gate is evaluated.").setOnMenuItemClickListener(item->{
                if(selectedSource>=0)nativeSetBreakpoint(handle,selectedSource,nativeIsBreakpoint(handle,selectedSource)==0?1:0);
                invalidate();return true;
            });
            debug.add("Toggle watchpoint — Pause when this gate reaches its watched value.").setOnMenuItemClickListener(item->{
                if(selectedSource>=0)nativeSetWatchpoint(handle,selectedSource,nativeIsWatchpoint(handle,selectedSource)==0?1:0,nativeGateValue(handle,selectedSource));
                invalidate();return true;
            });
            edit.add("More info: gate types — Gate behaviour and input requirements").setOnMenuItemClickListener(item->{showHelpEntry(9);return true;});
            android.view.SubMenu project=root.addSubMenu("Project files");
            project.add("Save project — Write the current circuit to local project storage.").setOnMenuItemClickListener(item->{saveProject();return true;});
            project.add("Load project — Replace the current circuit with the saved project.").setOnMenuItemClickListener(item->{loadProject();return true;});
            root.add("Help and feature information").setOnMenuItemClickListener(item->{showHelpCatalog();return true;});
            debug.add("Run performance benchmark — Compare Minimal and Advanced on a safe simulation copy.").setOnMenuItemClickListener(item->{new AlertDialog.Builder(MainActivity.this).setTitle("Performance benchmark").setMessage(nativeBenchmarkReport(handle)).setPositiveButton("Close",null).show();return true;});

            debug.add("Optimization analysis — Read-only report of graph rewrites and unsupported passes.").setOnMenuItemClickListener(item->{new AlertDialog.Builder(MainActivity.this).setTitle("Optimizer analysis").setMessage(nativeOptimizerReport(handle)).setPositiveButton("Close",null).show();return true;});
            debug.add("Toggle profiling — Count engine work; adds small measurement overhead.").setOnMenuItemClickListener(item->{nativeSetProfiling(handle,profilingEnabled?0:1);profilingEnabled=!profilingEnabled;Toast.makeText(MainActivity.this,profilingEnabled?"Profiling enabled":"Profiling disabled",Toast.LENGTH_SHORT).show();return true;});
            debug.add("View profiling counters — Inspect measured simulation and optimizer work.").setOnMenuItemClickListener(item->{new AlertDialog.Builder(MainActivity.this).setTitle("Simulation profile").setMessage(nativeProfileReport(handle)).setPositiveButton("Close",null).setNeutralButton("Reset counters",(d,w)->nativeResetProfile(handle)).show();return true;});
            debug.add("More info: optimization profiling").setOnMenuItemClickListener(item->{showHelpEntry(10);return true;});
            debug.add("More info: debugger — Breakpoints and watchpoints").setOnMenuItemClickListener(item->{showHelpEntry(3);return true;});
            project.add("More info: project files — Save format and load behaviour").setOnMenuItemClickListener(item->{showHelpEntry(7);return true;});
            android.view.SubMenu simulation=root.addSubMenu("Simulation");
            simulation.add("Run / pause — Continuously evaluate simulation ticks.").setOnMenuItemClickListener(item->{running=!running;invalidate();return true;});
            simulation.add("Step once — Advance the simulation by one tick.").setOnMenuItemClickListener(item->{nativeStep(handle);invalidate();return true;});
            simulation.add("Reverse one step — Restore the previous recorded simulation state.").setOnMenuItemClickListener(item->{nativeReverse(handle);invalidate();return true;});
            simulation.add("Reset — Return signal state and tick history to their initial values.").setOnMenuItemClickListener(item->{running=false;nativeReset(handle);clearSelection();invalidate();return true;});
            simulation.add("More info: simulation — Run, step, reverse and reset").setOnMenuItemClickListener(item->{showHelpEntry(0);return true;});
            menu.show();
        }
        @Override public boolean onKeyUp(int keyCode,KeyEvent event){
            int sharedKey=keyCode==KeyEvent.KEYCODE_DPAD_LEFT?37:keyCode==KeyEvent.KEYCODE_DPAD_RIGHT?39:keyCode==KeyEvent.KEYCODE_DPAD_UP?38:keyCode==KeyEvent.KEYCODE_DPAD_DOWN?40:(keyCode==KeyEvent.KEYCODE_ENTER||keyCode==KeyEvent.KEYCODE_DPAD_CENTER)?13:0;
            if(sharedKey!=0)nativeInputKey(handle,7,sharedKey,event.getEventTime());
            return super.onKeyUp(keyCode,event);
        }
        @Override public boolean onKeyDown(int keyCode,KeyEvent event){
            int sharedKey=keyCode==KeyEvent.KEYCODE_DPAD_LEFT?37:keyCode==KeyEvent.KEYCODE_DPAD_RIGHT?39:keyCode==KeyEvent.KEYCODE_DPAD_UP?38:keyCode==KeyEvent.KEYCODE_DPAD_DOWN?40:(keyCode==KeyEvent.KEYCODE_ENTER||keyCode==KeyEvent.KEYCODE_DPAD_CENTER)?13:0;
            if(sharedKey!=0)nativeInputKey(handle,6,sharedKey,event.getEventTime());
            switch(keyCode){
                case KeyEvent.KEYCODE_DPAD_LEFT:moveSelectionOrCursor(-1,0);return true;
                case KeyEvent.KEYCODE_DPAD_RIGHT:moveSelectionOrCursor(1,0);return true;
                case KeyEvent.KEYCODE_DPAD_UP:moveSelectionOrCursor(0,-1);return true;
                case KeyEvent.KEYCODE_DPAD_DOWN:moveSelectionOrCursor(0,1);return true;
                case KeyEvent.KEYCODE_DPAD_CENTER:
                case KeyEvent.KEYCODE_ENTER:
                    if(selectedSource>=0&&selectedSource<nativeGateCount(handle)&&nativeGateType(handle,selectedSource)==0)nativeActivateGateInput(handle,selectedSource);
                    invalidate();return true;
            }
            return super.onKeyDown(keyCode,event);
        }

        private boolean typeHasTwoInputs(int type){return type==2||type==3||type==4||type==6||type==7||type==9;}
        private int gateInputCount(int type){return type==2||type==3||type==4||type==6||type==7||type==9?2:(type==5||type==1?1:0);}
        void text(Canvas c,String s,float x,float y,int size,int color){p.setColor(color);p.setTextSize(size);c.drawText(s,x,y,p);}
        @Override protected void onDraw(Canvas c){
            super.onDraw(c);c.drawColor(UI_CANVAS);
            float sx=getWidth()/480f,sy=getHeight()/272f;c.save();c.scale(sx,sy);
            text(c,"CPUSim | 2D logic lab",14,24,16,Color.WHITE);
            long now=System.nanoTime();
            // One immutable native snapshot per frame avoids dozens of JNI crossings
            // and keeps gate/wire geometry internally consistent while rendering.
            int frameLength=nativeRenderSnapshot(handle,renderFrame,traceRoot,selectedWire);
            if(frameLength<7||frameLength>renderFrame.length){c.restore();postInvalidateDelayed(16);return;}
            int[] frame=renderFrame;
            int frameGates=frame[0],frameWires=frame[1];
            int frameGroups=frame[2];
            int expectedFrameLength=7+frameGates*8+frameWires*3+frameGroups*31+frameGates+frameWires;
            if(frameGates<0||frameGates>256||frameWires<0||frameWires>512||frameGroups<0||frameGroups>32||frameLength<expectedFrameLength){c.restore();postInvalidateDelayed(16);return;}
            long ticks=((long)frame[4]<<32)|(frame[3]&0xffffffffL);
            if(now-spsWindow>=1000000000L){measuredSps=(ticks-spsTicks)*1000000000L/Math.max(1,now-spsWindow);spsTicks=ticks;spsWindow=now;}
            text(c,"TICK "+ticks+"   "+(running?"RUNNING":"PAUSED")+"   SPS "+measuredSps,14,46,11,UI_UP);
            float usedMiB=Debug.getPss()/1024f;
            float coreMiB=nativeCoreMemoryBytes(handle)/(1024f*1024f);
            float coreLimitMiB=nativeCoreMemoryLimitBytes(handle)/(1024f*1024f);
            long memoryRejections=nativeCoreMemoryLimitRejections(handle);
            int memoryColor=coreMiB>=24f?Color.rgb(255,105,105):(coreMiB>=20f?Color.rgb(255,190,90):Color.rgb(130,230,150));
            text(c,String.format(java.util.Locale.US,"PSS %.1f MiB | CORE %.2f/%.0f MiB tracked%s",usedMiB,coreMiB,coreLimitMiB,memoryRejections>0?" LIMIT REJECTIONS "+memoryRejections:""),14,59,10,memoryColor);
            text(c,"Android: touch editor | PSP: controller-driven hierarchical menu",14,78,8,Color.rgb(255,190,90));
            text(c,"Both share simulation, save format and debugger markers",14,90,8,Color.LTGRAY);
            text(c,"Visual groups: select gates, then Edit > Group selected gates",14,102,8,Color.LTGRAY);
            int stop=frame[5],stopGate=frame[6];
            if(stop!=0)text(c,(stop==1?"BREAKPOINT":"WATCHPOINT")+" GATE "+stopGate,14,62,10,Color.rgb(255,190,90));
            else text(c,"D-pad: 20px grid | drag gates/pan | pinch zoom",14,62,9,Color.LTGRAY);
            c.save();c.translate(panX,panY);c.scale(zoom,zoom);
            p.setColor(UI_GRID);
            int gx0=(int)Math.floor((-panX/zoom)/24f)*24;
            int gx1=(int)Math.ceil(((480-panX)/zoom)/GRID_SPACING)*GRID_SPACING;
            int gy0=(int)Math.floor((-panY/zoom)/GRID_SPACING)*GRID_SPACING;
            int gy1=(int)Math.ceil(((272-panY)/zoom)/GRID_SPACING)*GRID_SPACING;
            for(int gx=gx0;gx<=gx1;gx+=GRID_SPACING)c.drawLine(gx,0,gx,272,p);for(int gy=gy0;gy<=gy1;gy+=GRID_SPACING)c.drawLine(0,gy,480,gy,p);
            if(areaDragging){
                float left=Math.min(areaX,areaNowX),right=Math.max(areaX,areaNowX);
                float top=Math.min(areaY,areaNowY),bottom=Math.max(areaY,areaNowY);
                p.setStyle(Paint.Style.FILL);p.setColor(Color.argb(58,35,155,255));
                c.drawRect(left,top,right,bottom,p);
                p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(1.5f);p.setColor(Color.argb(220,75,205,255));
                int gridStartX=(int)Math.ceil(left/(float)GRID_SPACING)*GRID_SPACING,gridStartY=(int)Math.ceil(top/(float)GRID_SPACING)*GRID_SPACING;
                for(int xx=gridStartX;xx<right;xx+=GRID_SPACING)c.drawLine(xx,top,xx,bottom,p);
                for(int yy=gridStartY;yy<bottom;yy+=GRID_SPACING)c.drawLine(left,yy,right,yy,p);
                p.setStrokeWidth(3);p.setColor(Color.rgb(90,220,255));c.drawRect(left,top,right,bottom,p);
                p.setStyle(Paint.Style.FILL);
            }
            int groupBase=7+frameGates*8+frameWires*3;
            for(int gi=0;gi<frame[2];gi++){
                int go=groupBase+gi*31;
                if(frame[go]==0||frame[go+2]==0)continue;
                int gl=frame[go+3],gt=frame[go+4],gr=frame[go+5],gb=frame[go+6];
                p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);p.setColor(UI_UP);
                c.drawRoundRect(gl,gt,gr,gb,12,12,p);p.setStyle(Paint.Style.FILL);
                StringBuilder groupLabel=new StringBuilder(24);
                for(int q=0;q<24&&frame[go+7+q]!=0;q++)groupLabel.append((char)frame[go+7+q]);
                p.setColor(UI_TEXT);p.setTextSize(10);c.drawText(groupLabel.toString(),gl+5,gt+11,p);
            }
            int gateCount=frameGates;
            if(selectedWire>=0&&(selectedWire>=frameWires||frame[7+gateCount*8+selectedWire*3]!=selectedWireFrom||frame[8+gateCount*8+selectedWire*3]!=selectedWireTo||frame[9+gateCount*8+selectedWire*3]!=selectedWirePin)){selectedWire=-1;selectedWireFrom=selectedWireTo=selectedWirePin=-1;}
            int traceBase=groupBase+frameGroups*31;
            int[] routed=nativeWireRoutes(handle);int routeOffset=0;
            for(int w=0;w<frameWires;w++){
                int wi=7+gateCount*8+w*3,a=frame[wi],b=frame[wi+1],f=frame[traceBase+gateCount+w];
                if(a<0||a>=gateCount||b<0||b>=gateCount)continue;
                int gateAOffset=7+a*8,gateBOffset=7+b*8;
                int input=frame[wi+2],ay=frame[gateAOffset+1],by=frame[gateBOffset+1];
                int targetY=by+((typeHasTwoInputs(frame[gateBOffset+2]))?(input==0?-12:12):0);
                p.setStrokeWidth(f!=0?5:2);p.setColor((f&4)!=0?UI_ORIGIN:((f&1)!=0?UI_UP:((f&2)!=0?UI_DOWN:(frame[gateAOffset+3]==1?UI_HIGH:UI_LOW))));
                int count=(routed!=null&&routeOffset<routed.length)?routed[routeOffset++]:0;
                if(count>0&&routeOffset+count*2<=routed.length){int px=0,py=0;for(int ri=0;ri<count;ri++){int rx=routed[routeOffset++],ry=routed[routeOffset++];if(ri>0)c.drawLine(px,py,rx,ry,p);px=rx;py=ry;}}
            }
            // Gate and wire geometry comes from the same packed frame snapshot above.
            for(int i=0;i<gateCount;i++){
                int gi=7+i*8,type=frame[gi+2],x=frame[gi],y=frame[gi+1],v=frame[gi+3];
                int tf=frame[traceBase+i];int[] gateColors={Color.rgb(40,115,190),Color.rgb(45,155,105),Color.rgb(120,85,180),Color.rgb(195,115,35),Color.rgb(170,145,45),Color.rgb(180,75,75),Color.rgb(85,100,180),Color.rgb(35,135,130),Color.rgb(65,125,145),Color.rgb(90,100,110)};
                p.setColor(selected[i]?UI_SELECT:((tf&4)!=0?UI_ORIGIN:((tf&1)!=0?UI_UP:((tf&2)!=0?UI_DOWN:(v==1?Color.rgb(34,145,91):gateColors[Math.max(0,Math.min(9,type))])))));
                c.drawRoundRect(x-GATE_HALF_W,y-GATE_HALF_H,x+GATE_HALF_W,y+GATE_HALF_H,9,9,p);
                p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(selected[i]?3:1.5f);p.setColor(selected[i]?UI_SELECT:UI_MUTED);
                c.drawRoundRect(x-GATE_HALF_W,y-GATE_HALF_H,x+GATE_HALF_W,y+GATE_HALF_H,9,9,p);p.setStyle(Paint.Style.FILL);
                String[] labels={"IN","OUT","AND","OR","XOR","NOT","NAND","NOR","CLK","CHIP"};
                p.setColor(UI_TEXT);p.setTextSize(12);p.setTextAlign(Paint.Align.CENTER);String label=type>=0&&type<labels.length?labels[type]:"?";
                if(nativeGateType(handle,i)==0)label += nativeInputMode(handle,i)==1?" [P]":" [T]";c.drawText(label,x,y+4,p);p.setTextAlign(Paint.Align.LEFT);p.setColor(v==1?Color.GREEN:Color.LTGRAY);c.drawCircle(x+GATE_HALF_W,y-GATE_HALF_H+3,4,p);
                if(frame[gi+6]!=0){p.setColor(Color.RED);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);c.drawCircle(x,y,25,p);p.setStyle(Paint.Style.FILL);}
                if(frame[gi+7]!=0){p.setColor(UI_UP);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(2);c.drawCircle(x,y,29,p);p.setStyle(Paint.Style.FILL);}
                int inputCount=gateInputCount(type);
                for(int pin=0;pin<inputCount;pin++){float py=y+(inputCount>1?(pin==0?-12:12):0);p.setColor(Color.rgb(12,18,26));c.drawCircle(x-GATE_HALF_W,py,PIN_RADIUS+1,p);p.setColor(UI_INPUT);c.drawCircle(x-GATE_HALF_W,py,PIN_RADIUS-2,p);}
                if(type!=1){p.setColor(Color.rgb(12,18,26));c.drawCircle(x+GATE_HALF_W,y,PIN_RADIUS+1,p);p.setColor(UI_OUTPUT);c.drawCircle(x+GATE_HALF_W,y,PIN_RADIUS-2,p);}
            }
            if(areaDragging){p.setColor(Color.argb(65,60,170,255));c.drawRect(Math.min(areaX,areaNowX),Math.min(areaY,areaNowY),Math.max(areaX,areaNowX),Math.max(areaY,areaNowY),p);p.setColor(Color.CYAN);p.setStyle(Paint.Style.STROKE);c.drawRect(Math.min(areaX,areaNowX),Math.min(areaY,areaNowY),Math.max(areaX,areaNowX),Math.max(areaY,areaNowY),p);p.setStyle(Paint.Style.FILL);}
            placementValid=selectedSource<0&&canPlace(cursorX,cursorY);
            if(selectedSource<0){
                p.setColor(placementValid?Color.argb(105,40,220,100):Color.argb(125,255,35,35));
                c.drawRoundRect(cursorX-GATE_HALF_W,cursorY-GATE_HALF_H,cursorX+GATE_HALF_W,cursorY+GATE_HALF_H,9,9,p);
                p.setColor(Color.WHITE);p.setStrokeWidth(1.5f);
                c.drawLine(cursorX-42,cursorY,cursorX+42,cursorY,p);
                c.drawLine(cursorX,cursorY-28,cursorX,cursorY+28,p);
            }
            c.restore();
            text(c,"ZOOM "+Math.round(zoom*100)+"%   Grid 20px",340,24,9,Color.LTGRAY);
            if(traceRoot>=0||selectedWire>=0){text(c,"TRACE LEGEND",14,119,9,Color.WHITE);text(c,"PURPLE: selected wire / trace origin",14,132,8,Color.rgb(235,70,220));text(c,"BLUE: upstream sources    ORANGE: downstream consumers",14,144,8,Color.rgb(160,190,215));}
            String[] buttons={"A","B","ADD","STEP","REV","RUN","RST","SAVE","LOAD"};
            for(int i=0;i<buttons.length;i++){int bx=4+i*53;p.setColor(Color.rgb(42,58,78));c.drawRoundRect(bx,226,bx+49,260,6,6,p);text(c,buttons[i],bx+5,248,10,Color.WHITE);}
            c.restore();
            if(running){if(now-lastFrame>100000000L){nativeStep(handle);lastFrame=now;if(nativeStopReason(handle)!=0)running=false;}postInvalidateDelayed(16);}
        }
        @Override public boolean onTouchEvent(MotionEvent e){
            float x=e.getX()*480f/getWidth(),y=e.getY()*272f/getHeight();
            int action=e.getActionMasked(),actionIndex=e.getActionIndex();
            if(action==MotionEvent.ACTION_DOWN||action==MotionEvent.ACTION_POINTER_DOWN){int i=actionIndex;nativeInputPointer(handle,2,e.getPointerId(i),Math.round(e.getX(i)*480f/getWidth()),Math.round(e.getY(i)*272f/getHeight()),e.getEventTime());}
            else if(action==MotionEvent.ACTION_MOVE){for(int i=0;i<e.getPointerCount();i++)nativeInputPointer(handle,1,e.getPointerId(i),Math.round(e.getX(i)*480f/getWidth()),Math.round(e.getY(i)*272f/getHeight()),e.getEventTime());}
            else if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP){int i=actionIndex;nativeInputPointer(handle,3,e.getPointerId(i),Math.round(e.getX(i)*480f/getWidth()),Math.round(e.getY(i)*272f/getHeight()),e.getEventTime());}
            else if(action==MotionEvent.ACTION_CANCEL){for(int i=0;i<e.getPointerCount();i++)nativeInputPointer(handle,4,e.getPointerId(i),Math.round(e.getX(i)*480f/getWidth()),Math.round(e.getY(i)*272f/getHeight()),e.getEventTime());}
            if(e.getAction()==MotionEvent.ACTION_DOWN){
                dragGate=-1;dragMoved=false;panning=false;downX=x;downY=y;lastTouchX=x;lastTouchY=y;
                float wx=(x-panX)/zoom,wy=(y-panY)/zoom;
                if(y<215)for(int i=0;i<nativeGateCount(handle);i++){float dx=wx-nativeGateX(handle,i),dy=wy-nativeGateY(handle,i);if(dx*dx+dy*dy<42*42){dragGate=i;break;}}
                if(y<215&&dragGate<0){float best=10f/zoom;int hit=-1;for(int w=0;w<nativeWireCount(handle);w++){int a=nativeWireFrom(handle,w),b=nativeWireTo(handle,w);if(a<0||b<0)continue;float ax=nativeGateX(handle,a)+34,ay=nativeGateY(handle,a),bx=nativeGateX(handle,b)-34,by=nativeGateY(handle,b),dx=bx-ax,dy=by-ay,len=dx*dx+dy*dy,t=len>0?Math.max(0,Math.min(1,((wx-ax)*dx+(wy-ay)*dy)/len)):0,ex=ax+t*dx,ey=ay+t*dy,dist=(float)Math.hypot(wx-ex,wy-ey);if(dist<best){best=dist;hit=w;}}if(hit>=0){if(selectedWire==hit){selectedWire=-1;selectedWireFrom=selectedWireTo=selectedWirePin=-1;Toast.makeText(MainActivity.this,"Wire trace cleared",Toast.LENGTH_SHORT).show();}else{selectedWire=hit;selectedWireFrom=nativeWireFrom(handle,hit);selectedWireTo=nativeWireTo(handle,hit);selectedWirePin=nativeWirePin(handle,hit);traceRoot=-1;Toast.makeText(MainActivity.this,"Selected wire "+hit,Toast.LENGTH_SHORT).show();}invalidate();return true;}}
                if(areaSelecting&&dragGate<0&&y<215){areaDragging=true;areaX=(x-panX)/zoom;areaY=(y-panY)/zoom;areaNowX=areaX;areaNowY=areaY;panning=false;}else panning=dragGate<0&&y<215;
                return true;
            }
            if(e.getAction()==MotionEvent.ACTION_POINTER_DOWN){
                if(e.getPointerCount()>=2){pinchDistance=spacing(e);pinchZoom=zoom;panning=false;dragGate=-1;}
                return true;
            }
            if(e.getAction()==MotionEvent.ACTION_MOVE&&e.getPointerCount()>=2){
                float d=spacing(e);
                if(pinchDistance>0){
                    float next=Math.max(0.35f,Math.min(3.0f,pinchZoom*d/pinchDistance));
                    float gestureScale=pinchDistance>0?d/pinchDistance:1f;
                    float gestureX=(e.getX(0)+e.getX(1))*0.5f*480f/getWidth(),gestureY=(e.getY(0)+e.getY(1))*0.5f*272f/getHeight();
                    nativeInputGesture(handle,5,e.getPointerCount(),Math.round(gestureX),Math.round(gestureY),0,0,gestureScale,0f,e.getEventTime());
                    float mx=(e.getX(0)+e.getX(1))*0.5f*480f/getWidth();
                    float my=(e.getY(0)+e.getY(1))*0.5f*272f/getHeight();
                    panX=mx-(mx-panX)*(next/zoom);panY=my-(my-panY)*(next/zoom);zoom=next;
                }
                invalidate();return true;
            }
            if(e.getAction()==MotionEvent.ACTION_MOVE&&dragGate>=0){
                if(Math.abs(x-downX)+Math.abs(y-downY)>5)dragMoved=true;
                if(dragMoved){
                    int nx=Math.round(((x-panX)/zoom)/20f)*20,ny=Math.round(((y-panY)/zoom)/20f)*20;
                    if(canMoveGate(dragGate,nx,ny))nativeMoveGate(handle,dragGate,nx,ny);
                }
                invalidate();return true;
            }
            if(e.getAction()==MotionEvent.ACTION_MOVE&&areaDragging){areaNowX=(x-panX)/zoom;areaNowY=(y-panY)/zoom;invalidate();return true;}
            if(e.getAction()==MotionEvent.ACTION_MOVE&&panning){
                int pdx=Math.round(x-lastTouchX),pdy=Math.round(y-lastTouchY);
                nativeInputGesture(handle,4,1,Math.round(x),Math.round(y),pdx,pdy,1f,0f,e.getEventTime());
                panX+=pdx;panY+=pdy;lastTouchX=x;lastTouchY=y;invalidate();return true;
            }
            if(e.getAction()==MotionEvent.ACTION_POINTER_UP){pinchDistance=0;return true;}
            if(e.getAction()==MotionEvent.ACTION_UP){
                if(areaDragging){selectArea(areaX,areaY,(x-panX)/zoom,(y-panY)/zoom);dragGate=-1;panning=false;return true;}
                if(dragGate>=0&&!dragMoved&&e.getEventTime()-e.getDownTime()>500){
                    nativeInputGesture(handle,3,1,Math.round(x),Math.round(y),0,0,1f,0f,e.getEventTime());
                    cursorX=nativeGateX(handle,dragGate);cursorY=nativeGateY(handle,dragGate);
                    showGridContextMenu();
                }else if(dragGate<0&&y<215&&e.getEventTime()-e.getDownTime()>500){
                    nativeInputGesture(handle,3,1,Math.round(x),Math.round(y),0,0,1f,0f,e.getEventTime());
                    cursorX=Math.round(((x-panX)/zoom)/20f)*20;
                    cursorY=Math.round(((y-panY)/zoom)/20f)*20;
                    showGridContextMenu();
                }else if(dragGate>=0&&!dragMoved&&nativeGateType(handle,dragGate)==0){
                    nativeActivateGateInput(handle,dragGate);
                }else if(dragGate<0&&y>220){
                    int button=(int)((x-4)/53);
                    switch(button){
                        case 0:nativeToggleInput(handle,0);break;
                        case 1:nativeToggleInput(handle,1);break;
                        case 2:if(placementValid){int id=nativeAddGate(handle,2,cursorX,cursorY);if(id>=0){clearSelection();selectedSource=id;selected[id]=true;cursorX+=60;}}break;
                        case 3:nativeStep(handle);break;
                        case 4:nativeReverse(handle);break;
                        case 5:running=!running;break;
                        case 6:running=false;nativeReset(handle);selectedSource=-1;break;
                        case 7:saveProject();break;
                        case 8:loadProject();break;
                    }
                }
                dragGate=-1;panning=false;pinchDistance=0;invalidate();return true;
            }
            return true;
        }
        private float spacing(MotionEvent e){
            if(e.getPointerCount()<2)return 0;
            float dx=e.getX(0)-e.getX(1),dy=e.getY(0)-e.getY(1);
            return (float)Math.sqrt(dx*dx+dy*dy);
        }
    }
}