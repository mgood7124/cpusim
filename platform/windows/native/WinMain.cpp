#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <cwchar>
#include <commdlg.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "sim.h"
#ifndef CPUSIM_BUILD_COMMIT
#define CPUSIM_BUILD_COMMIT "unknown"
#endif

namespace {
constexpr UINT ID_OPEN=1001, ID_SAVE=1002, ID_STEP=1003, ID_RUN=1004, ID_RESET=1005, ID_DEMO=1006;
constexpr UINT ID_PRESET_DESKTOP=1010, ID_PRESET_PSP=1011, ID_PRESET_ANDROID=1012, ID_REFRESH=1013, ID_CHECK_UPDATES=1020;
constexpr UINT TIMER_FRAME=1;
constexpr int TOOLBAR_H=48, STATUS_H=28;
struct GateView { int x,y,type,value; };
struct WireView { int from,to,input; };
struct App {
    CsSim sim{};
    CsRenderSnapshot snapshot{};
    std::mutex sim_mutex;
    std::atomic<bool> running{false}, stopping{false};
    std::thread worker;
    HWND hwnd=nullptr;
    bool smoke=false, smoke_demo=false, demo_loaded=false;
    int preset=0;
    int view_x=0,view_y=0;
    unsigned long long ticks=0;
    std::wstring status=L"Ready";
};
App* app=nullptr;

COLORREF rgb(int r,int g,int b){return RGB(r,g,b);}
void fill(HDC dc,const RECT& r,COLORREF c){HBRUSH b=CreateSolidBrush(c);FillRect(dc,&r,b);DeleteObject(b);}
void text(HDC dc,int x,int y,const std::wstring& s,COLORREF c=RGB(225,233,242),int size=14,bool bold=false){
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);HFONT f=CreateFontW(-size,0,0,0,bold?FW_SEMIBOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    HGDIOBJ old=SelectObject(dc,f);TextOutW(dc,x,y,s.c_str(),(int)s.size());SelectObject(dc,old);DeleteObject(f);
}
void publish(App* a){std::lock_guard<std::mutex> lock(a->sim_mutex);cs_render_snapshot_capture(&a->sim,&a->snapshot);a->ticks=a->snapshot.ticks;}
void worker_loop(App* a){
    auto next=std::chrono::steady_clock::now();
    while(!a->stopping.load()){
        if(!a->running.load()){std::this_thread::sleep_for(std::chrono::milliseconds(8));continue;}
        auto now=std::chrono::steady_clock::now();
        if(now<next){std::this_thread::sleep_until(next);continue;}
        {std::lock_guard<std::mutex> lock(a->sim_mutex);if(!cs_step(&a->sim)){a->running=false;}}
        publish(a);PostMessageW(a->hwnd,WM_APP+1,0,0);next=now+std::chrono::milliseconds(16);
    }
}
void update_window_title(HWND hwnd){
    RECT r{}; GetClientRect(hwnd,&r);
    wchar_t title[160];
    std::swprintf(title,sizeof(title)/sizeof(title[0]),L"CPUSim v0.4.0 — %d × %d",r.right-r.left,r.bottom-r.top);
    SetWindowTextW(hwnd,title);
}
void set_status(App* a,const std::wstring& s){a->status=s;InvalidateRect(a->hwnd,nullptr,FALSE);}
void check_updates(HWND hwnd){
    wchar_t exe[MAX_PATH]={}; DWORD n=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    if(!n||n>=MAX_PATH){set_status(app,L"Cannot locate application folder.");return;}
    std::wstring script=exe; auto pos=script.find_last_of(L"\\/");
    if(pos==std::wstring::npos){set_status(app,L"Cannot locate updater.");return;}
    script.resize(pos+1); script+=L"Update.ps1";
    if(GetFileAttributesW(script.c_str())==INVALID_FILE_ATTRIBUTES){
        set_status(app,L"Update.ps1 is missing. Reinstall the complete CPUSim package.");return;
    }
    std::wstring build_commit(CPUSIM_BUILD_COMMIT, CPUSIM_BUILD_COMMIT + std::char_traits<char>::length(CPUSIM_BUILD_COMMIT));
    std::wstring command=L"powershell.exe -NoProfile -ExecutionPolicy Bypass -File \""+script+L"\" -Check -ProcessId "+std::to_wstring(GetCurrentProcessId())+L" -CurrentVersion 0.4.0 -CurrentCommit "+build_commit;
    STARTUPINFOW si{}; si.cb=sizeof(si); PROCESS_INFORMATION pi{};
    if(!CreateProcessW(nullptr,command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){
        set_status(app,L"Could not start the update checker.");return;
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    set_status(app,L"Checking GitHub for updates...");
}
bool load_demo(HWND hwnd){
    app->running=false;
    bool ok=false;
    {
        std::lock_guard<std::mutex> lock(app->sim_mutex);
        ok=cs_load_builtin_demo(&app->sim)!=0;
        if(ok)cs_render_snapshot_capture(&app->sim,&app->snapshot);
    }
    app->demo_loaded=ok;
    set_status(app,ok?L"Built-in demo loaded: two inputs, AND gate and output.":L"Could not construct the built-in demo.");
    InvalidateRect(hwnd,nullptr,FALSE);
    return ok;
}
void choose_file(HWND hwnd,bool save){
    wchar_t path[MAX_PATH]={};OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=hwnd;ofn.lpstrFile=path;ofn.nMaxFile=MAX_PATH;
    ofn.lpstrFilter=L"CPUSim project (*.cps)\0*.cps\0All files (*.*)\0*.*\0";ofn.nFilterIndex=1;ofn.lpstrDefExt=L"cps";ofn.Flags=OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(!(save?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn)))return;
    char utf8[MAX_PATH*4]={};WideCharToMultiByte(CP_UTF8,0,path,-1,utf8,sizeof(utf8),nullptr,nullptr);
    bool ok=false;{std::lock_guard<std::mutex> lock(app->sim_mutex);ok=save?cs_save(&app->sim,utf8):cs_load(&app->sim,utf8);cs_render_snapshot_capture(&app->sim,&app->snapshot);}
    set_status(app,ok?(save?L"Project saved.":L"Project loaded."):L"Project operation failed.");InvalidateRect(hwnd,nullptr,FALSE);
}
void preset(HWND hwnd,int p){
    app->preset=p;RECT r{};SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
    int w=p==1?480:p==2?412:800,h=p==1?272:p==2?915:560;
    if(p!=0){double scale=std::min({1.0,(double)(r.right-r.left-40)/w,(double)(r.bottom-r.top-80)/h});w=(int)(w*scale);h=(int)(h*scale);}
    SetWindowPos(hwnd,nullptr,r.left+20,r.top+20,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
    set_status(app,p==1?L"PSP viewport preset":p==2?L"Android viewport preset (screen-fitted)":L"Resizable desktop viewport");
}
void draw_button(HDC dc,int x,const wchar_t* label,bool active=false){RECT r{x,7,x+78,41};fill(dc,r,active?rgb(48,105,150):rgb(48,59,72));SetTextColor(dc,RGB(240,245,250));SetBkMode(dc,TRANSPARENT);DrawTextW(dc,label,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
void render(HWND hwnd,HDC dc){
    RECT client{};GetClientRect(hwnd,&client);fill(dc,client,rgb(17,24,32));
    RECT toolbar{0,0,client.right,TOOLBAR_H};fill(dc,toolbar,rgb(32,40,51));
    draw_button(dc,8,L"Open");draw_button(dc,92,L"Save");draw_button(dc,176,L"Step");draw_button(dc,260,app->running?L"Pause":L"Run",app->running);draw_button(dc,344,L"Reset");
    text(dc,440,16,L"Window:",rgb(190,205,220),13);text(dc,510,16,app->preset==1?L"PSP":app->preset==2?L"Android":L"Desktop",rgb(225,233,242),13);
    RECT canvas{0,TOOLBAR_H,client.right,client.bottom-STATUS_H};fill(dc,canvas,rgb(17,24,32));
    HPEN grid=CreatePen(PS_SOLID,1,rgb(29,39,50));HGDIOBJ old=SelectObject(dc,grid);
    for(int x=0;x<client.right;x+=24){MoveToEx(dc,x,TOOLBAR_H,nullptr);LineTo(dc,x,client.bottom-STATUS_H);}
    for(int y=TOOLBAR_H;y<client.bottom-STATUS_H;y+=24){MoveToEx(dc,0,y,nullptr);LineTo(dc,client.right,y);}
    SelectObject(dc,old);DeleteObject(grid);

    CsRenderSnapshot snap{};{std::lock_guard<std::mutex> lock(app->sim_mutex);snap=app->snapshot;}
    POINT points[CS_MAX_GATES]{};
    for(int i=0;i<snap.gate_count;i++)points[i]={80+snap.gates[i].x*2-app->view_x,TOOLBAR_H+45+snap.gates[i].y*2-app->view_y};
    for(int i=0;i<snap.wire_count;i++){
        int f=snap.wires[i].from,t=snap.wires[i].to;
        if(f>=0&&f<snap.gate_count&&t>=0&&t<snap.gate_count){
            bool active=snap.gates[f].value!=0;
            HPEN wire=CreatePen(PS_SOLID,active?4:2,active?rgb(75,220,145):rgb(83,105,125));
            old=SelectObject(dc,wire);MoveToEx(dc,points[f].x,points[f].y,nullptr);LineTo(dc,points[t].x,points[t].y);
            SelectObject(dc,old);DeleteObject(wire);
        }
    }
    const COLORREF colors[]={rgb(40,115,190),rgb(45,155,105),rgb(120,85,180),rgb(195,115,35),rgb(170,145,45),rgb(180,75,75),rgb(85,100,180),rgb(35,135,130),rgb(65,125,145),rgb(90,100,110)};
    for(int i=0;i<snap.gate_count;i++){
        const CsGate& g=snap.gates[i];int type=std::clamp((int)g.type,0,9);
        RECT box{points[i].x-30,points[i].y-16,points[i].x+30,points[i].y+16};
        COLORREF face=g.value?rgb(34,145,91):colors[type];
        HBRUSH b=CreateSolidBrush(face);HPEN p=CreatePen(PS_SOLID,g.value?2:1,g.value?rgb(155,255,205):rgb(125,145,165));
        old=SelectObject(dc,p);HGDIOBJ ob=SelectObject(dc,b);RoundRect(dc,box.left,box.top,box.right,box.bottom,9,9);
        SelectObject(dc,old);SelectObject(dc,ob);DeleteObject(p);DeleteObject(b);
        wchar_t label[CS_NAME+1]{};for(int q=0;q<CS_NAME&&g.name[q];q++)label[q]=(unsigned char)g.name[q];
        if(!label[0])std::swprintf(label,sizeof(label)/sizeof(label[0]),L"%d",type);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));DrawTextW(dc,label,-1,&box,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    }
    RECT status{0,client.bottom-STATUS_H,client.right,client.bottom};fill(dc,status,rgb(32,40,51));
    CsMemoryStats mem{};cs_memory_stats_get(&mem);
    wchar_t metrics[256];std::swprintf(metrics,sizeof(metrics)/sizeof(metrics[0]),L"Ticks: %llu   Gates: %d   Wires: %d   Memory: %.1f / %.0f MiB (peak %.1f MiB)     %s",snap.ticks,snap.gate_count,snap.wire_count,mem.current_bytes/1048576.0,mem.limit_bytes/1048576.0,mem.peak_bytes/1048576.0,app->status.c_str());
    text(dc,10,client.bottom-22,metrics,rgb(205,215,225),12);
}
LRESULT CALLBACK wndproc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE: SetTimer(hwnd,TIMER_FRAME,33,nullptr);return 0;
    case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);RECT r{};GetClientRect(hwnd,&r);HDC back=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,std::max(1,r.right),std::max(1,r.bottom));HGDIOBJ prior=SelectObject(back,bitmap);render(hwnd,back);BitBlt(dc,0,0,r.right,r.bottom,back,0,0,SRCCOPY);SelectObject(back,prior);DeleteObject(bitmap);DeleteDC(back);EndPaint(hwnd,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_TIMER:InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_APP+1:InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_LBUTTONUP:{
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);RECT client{};GetClientRect(hwnd,&client);
        if(y<TOOLBAR_H){
            if(x<88)choose_file(hwnd,false);else if(x<172)choose_file(hwnd,true);
            else if(x<256){app->running=false;{std::lock_guard<std::mutex> l(app->sim_mutex);cs_step(&app->sim);}publish(app);}
            else if(x<340)app->running=!app->running;
            else if(x<424){app->running=false;{std::lock_guard<std::mutex> l(app->sim_mutex);cs_reset(&app->sim);}publish(app);set_status(app,L"Simulation reset.");}
        }else if(y<client.bottom-STATUS_H){
            CsRenderSnapshot snap{};{std::lock_guard<std::mutex> l(app->sim_mutex);snap=app->snapshot;}
            for(int i=0;i<snap.gate_count;i++)if(snap.gates[i].type==CS_INPUT){
                int gx=80+snap.gates[i].x*2-app->view_x,gy=TOOLBAR_H+45+snap.gates[i].y*2-app->view_y;
                if(abs(x-gx)<=34&&abs(y-gy)<=22){
                    app->running=false;
                    {std::lock_guard<std::mutex> l(app->sim_mutex);cs_set_input(&app->sim,i,!snap.gates[i].value);cs_render_snapshot_capture(&app->sim,&app->snapshot);}
                    set_status(app,L"Input toggled. Press Step or Run to propagate the change.");break;
                }
            }
        }
        InvalidateRect(hwnd,nullptr,FALSE);return 0;
    }
    case WM_COMMAND:switch(LOWORD(wp)){
      case ID_DEMO:load_demo(hwnd);return 0;case ID_OPEN:choose_file(hwnd,false);return 0;case ID_SAVE:choose_file(hwnd,true);return 0;
      case ID_STEP:app->running=false;{std::lock_guard<std::mutex> l(app->sim_mutex);cs_step(&app->sim);}publish(app);InvalidateRect(hwnd,nullptr,FALSE);return 0;
      case ID_RUN:app->running=!app->running;InvalidateRect(hwnd,nullptr,FALSE);return 0;
      case ID_RESET:app->running=false;{std::lock_guard<std::mutex> l(app->sim_mutex);cs_reset(&app->sim);}publish(app);InvalidateRect(hwnd,nullptr,FALSE);return 0;
      case ID_PRESET_DESKTOP:preset(hwnd,0);return 0;case ID_PRESET_PSP:preset(hwnd,1);return 0;case ID_PRESET_ANDROID:preset(hwnd,2);return 0;case ID_CHECK_UPDATES:check_updates(hwnd);return 0;}
      break;
    case WM_SIZE:{
        update_window_title(hwnd);RECT r{};GetClientRect(hwnd,&r);SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_RANGE|SIF_PAGE|SIF_POS;si.nMin=0;si.nMax=4096;si.nPage=(UINT)std::max(1,r.right);si.nPos=app->view_x;SetScrollInfo(hwnd,SB_HORZ,&si,TRUE);si.nPage=(UINT)std::max(1,r.bottom-TOOLBAR_H-STATUS_H);si.nPos=app->view_y;SetScrollInfo(hwnd,SB_VERT,&si,TRUE);InvalidateRect(hwnd,nullptr,FALSE);return 0;
    }
    case WM_MOUSEWHEEL:{int delta=GET_WHEEL_DELTA_WPARAM(wp);app->view_y=std::clamp(app->view_y-(delta/WHEEL_DELTA)*72,0,4096);SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_POS;si.nPos=app->view_y;SetScrollInfo(hwnd,SB_VERT,&si,TRUE);InvalidateRect(hwnd,nullptr,FALSE);return 0;}
    case WM_HSCROLL:case WM_VSCROLL:{
        bool horizontal=msg==WM_HSCROLL;int& pos=horizontal?app->view_x:app->view_y;SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_ALL;GetScrollInfo(hwnd,horizontal?SB_HORZ:SB_VERT,&si);
        switch(LOWORD(wp)){case SB_LINELEFT:case SB_LINEUP:pos=std::max(0,pos-32);break;case SB_LINERIGHT:case SB_LINEDOWN:pos+=32;break;case SB_PAGELEFT:case SB_PAGEUP:pos=std::max(0,pos-(int)si.nPage);break;case SB_PAGERIGHT:case SB_PAGEDOWN:pos+=(int)si.nPage;break;case SB_THUMBTRACK:case SB_THUMBPOSITION:pos=si.nTrackPos;break;case SB_TOP:pos=0;break;case SB_BOTTOM:pos=si.nMax;break;}
        pos=std::clamp(pos,0,4096);si.fMask=SIF_POS;si.nPos=pos;SetScrollInfo(hwnd,horizontal?SB_HORZ:SB_VERT,&si,TRUE);InvalidateRect(hwnd,nullptr,FALSE);return 0;
    }
    case WM_DESTROY:KillTimer(hwnd,TIMER_FRAME);app->stopping=true;app->running=false;PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
HMENU make_menu(){HMENU root=CreateMenu(),file=CreatePopupMenu(),sim=CreatePopupMenu(),view=CreatePopupMenu(),help=CreatePopupMenu();
    AppendMenuW(file,MF_STRING,ID_DEMO,L"Load built-in demo");AppendMenuW(file,MF_SEPARATOR,0,nullptr);AppendMenuW(file,MF_STRING,ID_OPEN,L"&Open...\tCtrl+O");AppendMenuW(file,MF_STRING,ID_SAVE,L"&Save...\tCtrl+S");AppendMenuW(root,MF_POPUP,(UINT_PTR)file,L"&File");
    AppendMenuW(sim,MF_STRING,ID_STEP,L"&Step");AppendMenuW(sim,MF_STRING,ID_RUN,L"&Run / Pause");AppendMenuW(sim,MF_STRING,ID_RESET,L"&Reset");AppendMenuW(root,MF_POPUP,(UINT_PTR)sim,L"&Simulation");
    AppendMenuW(view,MF_STRING,ID_PRESET_DESKTOP,L"&Desktop / Resizable");AppendMenuW(view,MF_STRING,ID_PRESET_PSP,L"&PSP (480 x 272)");AppendMenuW(view,MF_STRING,ID_PRESET_ANDROID,L"&Android (412 x 915)");AppendMenuW(root,MF_POPUP,(UINT_PTR)view,L"&Window");AppendMenuW(help,MF_STRING,ID_CHECK_UPDATES,L"Check for &Updates...");AppendMenuW(root,MF_POPUP,(UINT_PTR)help,L"&Help");return root;}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE, PWSTR command,int){
    App state;app=&state;state.smoke=command&&wcsstr(command,L"--smoke-test");state.smoke_demo=command&&wcsstr(command,L"--smoke-test-demo");
    SetProcessDPIAware();
    cs_init(&state.sim);cs_render_snapshot_capture(&state.sim,&state.snapshot);
    WNDCLASSW wc{};wc.lpfnWndProc=wndproc;wc.hInstance=instance;wc.lpszClassName=L"CPUSimNativeWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.hIcon=LoadIcon(nullptr,IDI_APPLICATION);
    if(!RegisterClassW(&wc))return 2;
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"CPUSim v0.4.0",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN|WS_HSCROLL|WS_VSCROLL,CW_USEDEFAULT,CW_USEDEFAULT,800,560,nullptr,make_menu(),instance,nullptr);
    if(!hwnd)return 3;state.hwnd=hwnd;ShowWindow(hwnd,SW_SHOW);update_window_title(hwnd);UpdateWindow(hwnd);if(state.smoke_demo&&!load_demo(hwnd)){DestroyWindow(hwnd);return 4;}
    state.worker=std::thread(worker_loop,&state);
    if(state.smoke)SetTimer(hwnd,99,2000,nullptr);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(msg.message==WM_TIMER&&msg.wParam==99){DestroyWindow(hwnd);continue;}TranslateMessage(&msg);DispatchMessageW(&msg);}
    state.stopping=true;state.running=false;if(state.worker.joinable())state.worker.join();
    return state.smoke_demo&&!state.demo_loaded?4:(int)msg.wParam;
}
