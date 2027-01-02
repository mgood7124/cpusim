#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <cwchar>
#include <commdlg.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <climits>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <fstream>
#include <sstream>
#include <memory>
#include <stdexcept>
#include <wininet.h>
#include <urlmon.h>
#include <bcrypt.h>
#include <shellapi.h>
#include "sim.h"
#include "cpusim_input.h"
#include "cpusim_components.h"
#include "cpusim_vector.h"
#include "ui_theme.h"
#ifndef CPUSIM_BUILD_COMMIT
#define CPUSIM_BUILD_COMMIT "unknown"
#endif
#ifndef CPUSIM_BUILD_VERSION
#define CPUSIM_BUILD_VERSION "unknown"
#endif

namespace {
constexpr UINT ID_OPEN=1001, ID_SAVE=1002, ID_STEP=1003, ID_RUN=1004, ID_RESET=1005, ID_DEMO=1006, ID_NEW=1007, ID_DELETE=1008, ID_REVERSE=1009, ID_UNDO=1015, ID_REDO=1016, ID_COPY=1017, ID_CUT=1018, ID_PASTE=1019, ID_DUPLICATE=1027;
constexpr UINT ID_INPUT_MODE=1021, ID_BREAKPOINT=1022, ID_WATCHPOINT=1023, ID_RENAME=1049;
constexpr UINT ID_ADD_INPUT=1030, ID_ADD_OUTPUT=1031, ID_ADD_AND=1032, ID_ADD_OR=1033, ID_ADD_XOR=1034, ID_ADD_NOT=1035, ID_ADD_NAND=1036, ID_ADD_NOR=1037, ID_ADD_CLOCK=1038;
constexpr UINT ID_OPT_MINIMAL=1040, ID_OPT_ADVANCED=1041, ID_PROFILING=1042, ID_PROFILE_REPORT=1043, ID_PROFILE_RESET=1044, ID_OPT_REPORT=1045, ID_GROUP=1046, ID_UNGROUP=1047, ID_FEATURE_GALLERY=1048, ID_ZOOM_OUT=1051, ID_ZOOM_IN=1052, ID_FIT_VIEW=1053;
constexpr UINT TIMER_METRICS=3;
constexpr UINT ID_PRESET_DESKTOP=1010, ID_PRESET_PSP=1011, ID_PRESET_ANDROID=1012, ID_REFRESH=1013, ID_SELECT_ALL=1014, ID_CHECK_UPDATES=1020;
constexpr UINT TIMER_FRAME=1, TIMER_LONG_PRESS=2;
constexpr int TOOLBAR_H=0, STATUS_H=28;
constexpr UINT ID_ANDROID_ROTATE=1054, ID_PRESET_ANDROID_TABLET=1055, ID_PRESET_ANDROID_SQUARE=1056, ID_PRESET_ANDROID_FOLDABLE_SQUARE=1057, ID_ANDROID_FOLD=1058;
constexpr UINT ID_CREATE_CHIP=1060,ID_DUPLICATE_CHIP=1061,ID_EDIT_CHIP=1062;
struct GateView { int x,y,type,value; };
struct WireView { int from,to,input; };
struct App {
    CsSim sim{};
    CsInputContext* input=nullptr;
    CsVectorCanvas* vector_canvas=nullptr;
    HDC vector_dc=nullptr;
    CsRenderSnapshot snapshot{};
    std::mutex sim_mutex;
    // UI input events are queued for the simulation thread. The window thread
    // must never wait for a simulation tick or mutate the live simulator.
    std::mutex input_mutex;
    std::vector<int> pending_inputs;
    std::atomic<bool> running{false}, stopping{false};
    std::thread worker;
    HWND hwnd=nullptr;
    bool smoke=false, smoke_demo=false, demo_loaded=false;
    HWND gallery_window=nullptr;
    HWND android_rotate_button=nullptr;
    HWND android_fold_button=nullptr;
    int preset=0;
    bool android_rotated=false;
    bool android_tablet=false;
    bool android_square=false;
    bool android_foldable=false;
    bool android_foldable_square=false;
    bool android_unfolded=false;
    int view_x=0,view_y=0;
    double zoom=1.0;
    std::atomic<unsigned long long> ticks{0};
    double current_tps=0.0,average_tps=0.0;
    unsigned long long metric_last_ticks=0,metric_accumulated_ticks=0;
    std::chrono::steady_clock::time_point metric_last_time{},metric_start_time{};
    int context_gate=-1,connection_source=-1,placement_x=0,placement_y=0,selected_gate=-1;
    bool selected_gates[CS_MAX_GATES]{};
    std::vector<std::unique_ptr<CsSim>> undo_stack,redo_stack;
    std::vector<CsGate> clipboard_gates;
    std::vector<CsWire> clipboard_wires;
    int selected_wire=-1;
    int highlighted_input_gate=-1,highlighted_input_index=-1;
    bool wire_drag_active=false;int wire_drag_endpoint=-1,wire_drag_target=-1;CsWire wire_drag_original{};
    bool connection_drag_active=false;int connection_drag_source=-1,connection_drag_target=-1,connection_drag_input=-1;POINT connection_drag_cursor{};
    bool input_rewire_active=false;int input_rewire_target=-1,input_rewire_target_input=-1;CsWire input_rewire_original{};POINT input_rewire_cursor{};
    POINT mouse_down{},gate_drag_anchor{},last_canvas_pointer{};
    bool last_canvas_pointer_valid=false;
    int gate_drag_start_x[CS_MAX_GATES]{},gate_drag_start_y[CS_MAX_GATES]{};
    bool mouse_pan_active=false,mouse_pan_moved=false,mouse_gate_drag_active=false;
    double wheel_remainder_x=0.0,wheel_remainder_y=0.0;
    POINT gesture_pan_last{};
    bool gesture_pan_active=false;
    bool placement_from_context=false;
    std::wstring status=L"Ready";
    struct TouchContact { UINT32 id=0; POINT start{}; DWORD started=0; bool active=false; bool moved=false; };
    TouchContact touch[2]{};
    bool touch_context_candidate=false;
    int context_input=-1;
    bool long_press_fired=false;
    bool suppress_touch_click=false;
};
App* app=nullptr;
uint64_t input_timestamp(){
    return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
void submit_native_input(App* a,const CsInputEvent& event){
    if(a&&a->input)cs_input_push(a->input,&event);
}
void drain_native_input(App* a){
    if(!a||!a->input)return;
    CsInputEvent queued{};
    while(cs_input_poll(a->input,&queued))cs_input_dispatch(a->input,&queued);
    cs_input_advance_time(a->input,input_timestamp());
}
void native_pointer_event(App* a,uint32_t type,uint32_t device,uint32_t pointer,
                          int x,int y,uint32_t button=0){
    CsInputEvent event{};event.type=type;event.device=device;event.pointer_id=pointer;
    event.code=button;event.x=x;event.y=y;event.timestamp=input_timestamp();
    submit_native_input(a,event);
}

CsColor vector_color(COLORREF color){return {GetRValue(color),GetGValue(color),GetBValue(color),255};}
void vector_line_backend(void* user,CsVec2 a,CsVec2 b,CsColor color,float width){
    App* state=(App*)user;if(!state||!state->vector_dc)return;HPEN pen=CreatePen(PS_SOLID,std::max(1,(int)std::lround(width)),RGB(color.r,color.g,color.b));
    HGDIOBJ old=SelectObject(state->vector_dc,pen);MoveToEx(state->vector_dc,(int)std::lround(a.x),(int)std::lround(a.y),nullptr);LineTo(state->vector_dc,(int)std::lround(b.x),(int)std::lround(b.y));SelectObject(state->vector_dc,old);DeleteObject(pen);
}
void vector_rect_backend(void* user,CsRect bounds,CsVectorStyle style){
    App* state=(App*)user;if(!state||!state->vector_dc)return;RECT r{(LONG)std::lround(bounds.x),(LONG)std::lround(bounds.y),(LONG)std::lround(bounds.x+bounds.width),(LONG)std::lround(bounds.y+bounds.height)};
    HBRUSH brush=style.filled?CreateSolidBrush(RGB(style.fill.r,style.fill.g,style.fill.b)):(HBRUSH)GetStockObject(HOLLOW_BRUSH);
    HPEN pen=style.stroke_width>0?CreatePen(PS_SOLID,std::max(1,(int)std::lround(style.stroke_width)),RGB(style.stroke.r,style.stroke.g,style.stroke.b)):(HPEN)GetStockObject(NULL_PEN);
    HGDIOBJ old_brush=SelectObject(state->vector_dc,brush),old_pen=SelectObject(state->vector_dc,pen);
    int radius=std::max(2,(int)std::lround(std::min(bounds.width,bounds.height)*0.32f));RoundRect(state->vector_dc,r.left,r.top,r.right,r.bottom,radius,radius);
    SelectObject(state->vector_dc,old_brush);SelectObject(state->vector_dc,old_pen);if(style.filled)DeleteObject(brush);if(style.stroke_width>0)DeleteObject(pen);
}
void vector_circle_backend(void* user,CsVec2 center,float radius,CsVectorStyle style){
    App* state=(App*)user;if(!state||!state->vector_dc)return;HBRUSH brush=style.filled?CreateSolidBrush(RGB(style.fill.r,style.fill.g,style.fill.b)):(HBRUSH)GetStockObject(HOLLOW_BRUSH);
    HPEN pen=style.stroke_width>0?CreatePen(PS_SOLID,std::max(1,(int)std::lround(style.stroke_width)),RGB(style.stroke.r,style.stroke.g,style.stroke.b)):(HPEN)GetStockObject(NULL_PEN);
    HGDIOBJ old_brush=SelectObject(state->vector_dc,brush),old_pen=SelectObject(state->vector_dc,pen);
    int r=(int)std::lround(radius);Ellipse(state->vector_dc,(int)std::lround(center.x)-r,(int)std::lround(center.y)-r,(int)std::lround(center.x)+r,(int)std::lround(center.y)+r);
    SelectObject(state->vector_dc,old_brush);SelectObject(state->vector_dc,old_pen);if(style.filled)DeleteObject(brush);if(style.stroke_width>0)DeleteObject(pen);
}
void vector_polyline_backend(void* user,const CsVec2* points,uint32_t count,CsColor color,float width){
    App* state=(App*)user;if(!state||!state->vector_dc||!points||count<2)return;std::vector<POINT> converted(count);
    for(uint32_t i=0;i<count;i++)converted[i]={(LONG)std::lround(points[i].x),(LONG)std::lround(points[i].y)};
    HPEN pen=CreatePen(PS_SOLID,std::max(1,(int)std::lround(width)),RGB(color.r,color.g,color.b));HGDIOBJ old=SelectObject(state->vector_dc,pen);
    Polyline(state->vector_dc,converted.data(),(int)converted.size());SelectObject(state->vector_dc,old);DeleteObject(pen);
}
CsVectorCanvas* create_windows_vector_canvas(App* state){
    CsVectorBackend backend{};backend.user=state;backend.line=vector_line_backend;backend.rect=vector_rect_backend;backend.circle=vector_circle_backend;backend.polyline=vector_polyline_backend;
    return cs_vector_create(&backend);
}
COLORREF rgb(int r,int g,int b){return RGB(r,g,b);}
void fill(HDC dc,const RECT& r,COLORREF c){HBRUSH b=CreateSolidBrush(c);FillRect(dc,&r,b);DeleteObject(b);}
void text(HDC dc,int x,int y,const std::wstring& s,COLORREF c=RGB(225,233,242),int size=14,bool bold=false){
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c);HFONT f=CreateFontW(-size,0,0,0,bold?FW_SEMIBOLD:FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    HGDIOBJ old=SelectObject(dc,f);TextOutW(dc,x,y,s.c_str(),(int)s.size());SelectObject(dc,old);DeleteObject(f);
}
void publish(App* a){std::lock_guard<std::mutex> lock(a->sim_mutex);cs_render_snapshot_capture(&a->sim,&a->snapshot);a->ticks.store(a->snapshot.ticks);}
void queue_input_activation(App* a,int gate){
    {std::lock_guard<std::mutex> lock(a->input_mutex);a->pending_inputs.push_back(gate);}
}
void worker_loop(App* a){
    using clock=std::chrono::steady_clock;
    auto next=clock::now(),last_publish=next;
    constexpr auto tick_interval=std::chrono::milliseconds(1);
    constexpr auto publish_interval=std::chrono::milliseconds(16);
    while(!a->stopping.load()){
        std::vector<int> inputs;
        {std::lock_guard<std::mutex> lock(a->input_mutex);inputs.swap(a->pending_inputs);}
        if(!inputs.empty()){
            {std::lock_guard<std::mutex> lock(a->sim_mutex);for(int gate:inputs)cs_activate_input(&a->sim,gate);}
            publish(a);PostMessageW(a->hwnd,WM_APP+1,0,0);
        }
        if(!a->running.load()){std::this_thread::sleep_for(std::chrono::milliseconds(2));next=clock::now();last_publish=next;continue;}
        auto now=clock::now();
        if(now<next){std::this_thread::sleep_until(next);continue;}
        {std::lock_guard<std::mutex> lock(a->sim_mutex);if(!cs_step(&a->sim))a->running=false;}
        next+=tick_interval;now=clock::now();
        if(now-next>std::chrono::milliseconds(50))next=now+tick_interval;
        if(now-last_publish>=publish_interval){publish(a);PostMessageW(a->hwnd,WM_APP+1,0,0);last_publish=now;}
    }
}
void update_window_title(HWND hwnd){
    RECT r{}; GetClientRect(hwnd,&r);
    wchar_t title[160];
    std::wstring version(CPUSIM_BUILD_VERSION,CPUSIM_BUILD_VERSION+std::char_traits<char>::length(CPUSIM_BUILD_VERSION));
    std::swprintf(title,sizeof(title)/sizeof(title[0]),L"CPUSim v%ls — %d × %d",version.c_str(),r.right-r.left,r.bottom-r.top);
    SetWindowTextW(hwnd,title);
}
void set_status(App* a,const std::wstring& s){a->status=s;InvalidateRect(a->hwnd,nullptr,FALSE);}
void history_record(App* a){try{auto state=std::make_unique<CsSim>();{std::lock_guard<std::mutex> lock(a->sim_mutex);*state=a->sim;}a->undo_stack.push_back(std::move(state));if(a->undo_stack.size()>4)a->undo_stack.erase(a->undo_stack.begin());a->redo_stack.clear();}catch(const std::bad_alloc&){} }
bool history_restore(App* a,bool undo){auto& source=undo?a->undo_stack:a->redo_stack;auto& destination=undo?a->redo_stack:a->undo_stack;if(source.empty())return false;try{auto current=std::make_unique<CsSim>();{std::lock_guard<std::mutex> lock(a->sim_mutex);*current=a->sim;a->sim=*source.back();source.pop_back();destination.push_back(std::move(current));if(destination.size()>4)destination.erase(destination.begin());cs_render_snapshot_capture(&a->sim,&a->snapshot);a->ticks.store(a->snapshot.ticks);}a->selected_gate=-1;a->selected_wire=-1;std::fill(std::begin(a->selected_gates),std::end(a->selected_gates),false);a->connection_source=-1;return true;}catch(const std::bad_alloc&){return false;}}
bool clipboard_copy(App* a,bool cut){
    CsRenderSnapshot snap{};std::vector<CsGate> gate_state;
    {std::lock_guard<std::mutex> lock(a->sim_mutex);snap=a->snapshot;gate_state.assign(a->sim.gates,a->sim.gates+a->sim.gate_count);}
    int remap[CS_MAX_GATES];std::fill(std::begin(remap),std::end(remap),-1);
    std::vector<CsGate> gates;std::vector<CsWire> wires;
    for(int i=0;i<snap.gate_count;i++)if(a->selected_gates[i]||i==a->selected_gate){remap[i]=(int)gates.size();gates.push_back(gate_state[i]);}
    if(gates.empty())return false;
    for(int i=0;i<snap.wire_count;i++){const CsWire& w=snap.wires[i];if(w.from>=0&&w.from<snap.gate_count&&w.to>=0&&w.to<snap.gate_count&&remap[w.from]>=0&&remap[w.to]>=0){CsWire c=w;c.from=(int16_t)remap[w.from];c.to=(int16_t)remap[w.to];wires.push_back(c);}}
    a->clipboard_gates.swap(gates);a->clipboard_wires.swap(wires);
    if(cut){history_record(a);std::lock_guard<std::mutex> lock(a->sim_mutex);for(int i=snap.gate_count-1;i>=0;i--)if(remap[i]>=0)cs_remove_gate(&a->sim,i);cs_render_snapshot_capture(&a->sim,&a->snapshot);a->selected_gate=-1;a->selected_wire=-1;std::fill(std::begin(a->selected_gates),std::end(a->selected_gates),false);}
    return true;
}
bool clipboard_paste(App* a,int duplicate){
    if(a->clipboard_gates.empty())return false;
    history_record(a);int ids[CS_MAX_GATES];std::fill(std::begin(ids),std::end(ids),-1);
    bool ok=true;
    {std::lock_guard<std::mutex> lock(a->sim_mutex);
      for(size_t i=0;i<a->clipboard_gates.size();i++){const CsGate& g=a->clipboard_gates[i];int id=cs_add_gate(&a->sim,(CsGateType)g.type,(int)g.x+32,(int)g.y+32,g.name);if(id<0){ok=false;break;}ids[i]=id;if(g.type==CS_INPUT)cs_set_input_mode(&a->sim,id,g.input_mode);}
      if(ok)for(const CsWire& w:a->clipboard_wires){if(w.from<0||w.to<0||w.from>=(int)a->clipboard_gates.size()||w.to>=(int)a->clipboard_gates.size()||!cs_connect(&a->sim,ids[w.from],ids[w.to],w.input)){ok=false;break;}}
      if(!ok){for(int i=CS_MAX_GATES-1;i>=0;i--)if(ids[i]>=0)cs_remove_gate(&a->sim,ids[i]);}
      cs_render_snapshot_capture(&a->sim,&a->snapshot);
    }
    if(ok){std::fill(std::begin(a->selected_gates),std::end(a->selected_gates),false);for(size_t i=0;i<a->clipboard_gates.size();i++)a->selected_gates[ids[i]]=true;a->selected_gate=ids[0];a->selected_wire=-1;set_status(a,duplicate?L"Components duplicated.":L"Components pasted. Drag the selection to reposition.");}
    else set_status(a,L"Paste failed: simulator capacity or connection limit reached.");
    return ok;
}
std::wstring json_string(const std::string& json,const std::string& key){
    const std::string token="\""+key+"\"";size_t p=json.find(token);if(p==std::string::npos)return {};
    p=json.find(':',p+token.size());if(p==std::string::npos)return {};p=json.find('"',p+1);if(p==std::string::npos)return {};
    std::string out;for(++p;p<json.size();++p){char c=json[p];if(c=='"')break;if(c=='\\'&&p+1<json.size()){char e=json[++p];switch(e){case '"':case '\\':case '/':out+=e;break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;default:out+=e;break;}}else out+=c;}
    return std::wstring(out.begin(),out.end());
}
std::string read_url(const wchar_t* url){
    HINTERNET session=InternetOpenW(L"CPUSim-Updater/1.0",INTERNET_OPEN_TYPE_PRECONFIG,nullptr,nullptr,0);if(!session)return {};
    HINTERNET request=InternetOpenUrlW(session,url,nullptr,0,INTERNET_FLAG_RELOAD|INTERNET_FLAG_NO_CACHE_WRITE|INTERNET_FLAG_SECURE,0);
    std::string data;if(request){char buffer[8192];DWORD got=0;while(InternetReadFile(request,buffer,sizeof(buffer),&got)&&got){if(data.size()+got>2*1024*1024){data.clear();break;}data.append(buffer,got);}InternetCloseHandle(request);}
    InternetCloseHandle(session);return data;
}
bool sha256_file(const std::wstring& path,std::wstring& hex){
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;DWORD objSize=0,cb=0,hashSize=0;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
    bool ok=BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,(PUCHAR)&objSize,sizeof(objSize),&cb,0)>=0&&BCryptGetProperty(alg,BCRYPT_HASH_LENGTH,(PUCHAR)&hashSize,sizeof(hashSize),&cb,0)>=0;
    std::vector<UCHAR> object(objSize),digest(hashSize);if(ok)ok=BCryptCreateHash(alg,&hash,object.data(),objSize,nullptr,0,0)>=0;
    std::ifstream f(path,std::ios::binary);char buffer[65536];while(ok&&f){f.read(buffer,sizeof(buffer));auto n=f.gcount();if(n>0)ok=BCryptHashData(hash,(PUCHAR)buffer,(ULONG)n,0)>=0;}
    if(ok)ok=BCryptFinishHash(hash,digest.data(),hashSize,0)>=0;
    if(hash)BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(alg,0);
    if(!ok)return false;static const wchar_t digits[]=L"0123456789abcdef";hex.clear();for(UCHAR b:digest){hex+=digits[b>>4];hex+=digits[b&15];}return true;
}
bool download_url(const std::wstring& url,const std::wstring& path){
    return URLDownloadToFileW(nullptr,url.c_str(),path.c_str(),0,nullptr)==S_OK;
}
void update_status(HWND hwnd,const std::wstring& value){
    auto* copy=new(std::nothrow) std::wstring(value);if(copy&&!PostMessageW(hwnd,WM_APP+2,0,(LPARAM)copy))delete copy;
}
void apply_update_mode(const wchar_t* source,const wchar_t* target,DWORD parentPid){
    HANDLE parent=OpenProcess(SYNCHRONIZE,FALSE,parentPid);if(parent){WaitForSingleObject(parent,60000);CloseHandle(parent);}
    std::wstring backup=std::wstring(target)+L".previous";
    DeleteFileW(backup.c_str());
    if(!CopyFileW(target,backup.c_str(),FALSE)||!CopyFileW(source,target,FALSE)){
        CopyFileW(backup.c_str(),target,FALSE);MessageBoxW(nullptr,L"CPUSim could not replace the installed executable. The previous version was restored.",L"CPUSim Update",MB_OK|MB_ICONERROR);return;
    }
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    std::wstring cmd=L"\""+std::wstring(target)+L"\"";
    if(CreateProcessW(target,cmd.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}
    else{DeleteFileW(target);CopyFileW(backup.c_str(),target,FALSE);MessageBoxW(nullptr,L"The updated CPUSim could not be started. The previous version was restored.",L"CPUSim Update",MB_OK|MB_ICONERROR);}
    MoveFileExW(source,nullptr,MOVEFILE_DELAY_UNTIL_REBOOT);
}

constexpr int UPDATE_PROMPT_YES=1, UPDATE_PROMPT_NO=2;
std::wstring update_prompt_text;
int update_prompt_result=UPDATE_PROMPT_NO;
LRESULT CALLBACK update_prompt_proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    switch(m){
    case WM_CREATE:{
        HFONT font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
        HWND edit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",update_prompt_text.c_str(),
            WS_CHILD|WS_VISIBLE|WS_VSCROLL|ES_LEFT|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY,
            12,12,680,500,w,(HMENU)10,GetModuleHandleW(nullptr),nullptr);
        HWND yes=CreateWindowW(L"BUTTON",L"Download and install",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,
            0,0,150,30,w,(HMENU)UPDATE_PROMPT_YES,GetModuleHandleW(nullptr),nullptr);
        HWND no=CreateWindowW(L"BUTTON",L"Cancel",WS_CHILD|WS_VISIBLE|WS_TABSTOP,
            0,0,100,30,w,(HMENU)UPDATE_PROMPT_NO,GetModuleHandleW(nullptr),nullptr);
        SendMessageW(edit,WM_SETFONT,(WPARAM)font,TRUE);SendMessageW(yes,WM_SETFONT,(WPARAM)font,TRUE);SendMessageW(no,WM_SETFONT,(WPARAM)font,TRUE);
        return 0;
    }
    case WM_SIZE:{
        int width=LOWORD(lp),height=HIWORD(lp),buttonY=height-48;
        HWND edit=GetDlgItem(w,10),yes=GetDlgItem(w,UPDATE_PROMPT_YES),no=GetDlgItem(w,UPDATE_PROMPT_NO);
        if(edit)MoveWindow(edit,12,12,std::max(100,width-24),std::max(80,height-72),TRUE);
        if(yes)MoveWindow(yes,width-232,buttonY,150,30,TRUE);
        if(no)MoveWindow(no,width-72,buttonY,60,30,TRUE);
        return 0;
    }
    case WM_COMMAND:
        if(LOWORD(wp)==UPDATE_PROMPT_YES||LOWORD(wp)==UPDATE_PROMPT_NO){update_prompt_result=LOWORD(wp);DestroyWindow(w);return 0;}
        break;
    case WM_CLOSE:update_prompt_result=UPDATE_PROMPT_NO;DestroyWindow(w);return 0;
    }
    return DefWindowProcW(w,m,wp,lp);
}
int show_update_prompt(HWND owner,const std::wstring& text){
    update_prompt_text=text;update_prompt_result=UPDATE_PROMPT_NO;
    RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int width=std::min(760,(int)(work.right-work.left-40));
    int height=std::min(640,(int)(work.bottom-work.top-40));
    EnableWindow(owner,FALSE);
    HWND dialog=CreateWindowExW(WS_EX_DLGMODALFRAME,L"CPUSimUpdatePrompt",L"CPUSim Update Available",
        WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_VISIBLE,
        work.left+((work.right-work.left)-width)/2,work.top+((work.bottom-work.top)-height)/2,
        width,height,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!dialog){EnableWindow(owner,TRUE);return UPDATE_PROMPT_NO;}
    SetFocus(GetDlgItem(dialog,10));
    MSG msg{};
    while(IsWindow(dialog)&&GetMessageW(&msg,nullptr,0,0)>0){
        if(!IsDialogMessageW(dialog,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    EnableWindow(owner,TRUE);SetForegroundWindow(owner);
    return update_prompt_result;
}

void check_updates(HWND hwnd){
    set_status(app,L"Checking GitHub for updates...");
    std::thread([hwnd](){
        try{
            std::string releases=read_url(L"https://api.github.com/repos/mgood7124/cpusim/releases?per_page=30");
            if(releases.empty())throw std::runtime_error("Could not contact GitHub.");
            size_t p=releases.find("update-manifest.json");
            if(p==std::string::npos)throw std::runtime_error("No published update manifest was found.");
            size_t urlKey=releases.find("\"browser_download_url\"",p);if(urlKey==std::string::npos)throw std::runtime_error("The update manifest URL is missing.");
            size_t q=releases.find(':',urlKey);if(q==std::string::npos)throw std::runtime_error("Invalid update manifest URL.");q=releases.find('"',q+1);if(q==std::string::npos)throw std::runtime_error("Invalid update manifest URL.");size_t z=releases.find('"',q+1);if(z==std::string::npos)throw std::runtime_error("Invalid update manifest URL.");
            std::string urlText=releases.substr(q+1,z-q-1);std::wstring manifestUrl(urlText.begin(),urlText.end());
            if(manifestUrl.find(L"https://github.com/mgood7124/cpusim/releases/download/")!=0)throw std::runtime_error("Update manifest is not hosted by the official CPUSim repository.");
            wchar_t tempDir[MAX_PATH]{},tempFile[MAX_PATH]{};GetTempPathW(MAX_PATH,tempDir);GetTempFileNameW(tempDir,L"cpm",0,tempFile);
            std::wstring manifestPath=tempFile;
            if(!download_url(manifestUrl,manifestPath))throw std::runtime_error("Could not download the update manifest.");
            std::ifstream mf(manifestPath,std::ios::binary);std::string manifest((std::istreambuf_iterator<char>(mf)),{ });DeleteFileW(manifestPath.c_str());
            std::wstring version=json_string(manifest,"version"),commit=json_string(manifest,"commit"),asset=json_string(manifest,"windows_x64"),expected=json_string(manifest,"windows_x64"),notes=json_string(manifest,"notes");
            size_t assets=manifest.find("\"assets\"");size_t sha=manifest.find("\"sha256\"");
            if(version.empty()||commit.size()!=40||assets==std::string::npos||sha==std::string::npos)throw std::runtime_error("The update manifest is incomplete.");
            auto extract_after=[&](size_t from,const std::string& key){return json_string(manifest.substr(from),key);};
            asset=extract_after(assets,"windows_x64");expected=extract_after(sha,"windows_x64");
            if(asset.find(L"https://github.com/mgood7124/cpusim/releases/download/")!=0||expected.size()!=64)throw std::runtime_error("The Windows update package or checksum is invalid.");
            std::wstring installedCommit(CPUSIM_BUILD_COMMIT,CPUSIM_BUILD_COMMIT+std::char_traits<char>::length(CPUSIM_BUILD_COMMIT));
            std::wstring installedVersion(CPUSIM_BUILD_VERSION,CPUSIM_BUILD_VERSION+std::char_traits<char>::length(CPUSIM_BUILD_VERSION));
            if(version==installedVersion&&commit==installedCommit){MessageBoxW(hwnd,L"CPUSim is up to date.",L"CPUSim Updates",MB_OK|MB_ICONINFORMATION);update_status(hwnd,L"Up to date.");return;}
            if(installedCommit.size()!=40)throw std::runtime_error("This build does not contain a valid source commit, so the complete update history cannot be calculated safely.");
            std::wstring compareBase=L"https://api.github.com/repos/mgood7124/cpusim/compare/"+installedCommit+L"..."+commit;
            std::wstring allChanges;unsigned changeCount=0,totalCommits=0;
            for(unsigned page=1;;++page){
                std::wstring pageUrl=compareBase+L"?per_page=100&page="+std::to_wstring(page);
                std::string comparison=read_url(pageUrl.c_str());
                size_t commitsPos=comparison.find("\"commits\"");
                if(comparison.empty()||commitsPos==std::string::npos||comparison.find("\"ahead_by\"")==std::string::npos)
                    throw std::runtime_error("GitHub could not provide the complete commit history between this installation and the latest release. The update has not been offered to avoid showing incomplete change information.");
                if(page==1){
                    size_t totalPos=comparison.find("\"total_commits\"");
                    if(totalPos==std::string::npos)throw std::runtime_error("GitHub did not report the total number of commits in this update.");
                    totalPos=comparison.find(':',totalPos);
                    if(totalPos==std::string::npos)throw std::runtime_error("The update history response is malformed.");
                    totalCommits=(unsigned)std::stoul(comparison.substr(totalPos+1));
                    if(totalCommits==0)throw std::runtime_error("No commits were found between this installation and the latest release.");
                }
                size_t commitsEnd=comparison.find("\"files\"",commitsPos);
                if(commitsEnd==std::string::npos)commitsEnd=comparison.size();
                std::string commitList=comparison.substr(commitsPos,commitsEnd-commitsPos);
                size_t cursor=0;
                while((cursor=commitList.find("\"message\"",cursor))!=std::string::npos){
                    std::wstring entry=json_string(commitList.substr(cursor),"message");cursor+=9;
                    if(entry.empty())continue;
                    ++changeCount;
                    allChanges+=L"• "+entry+L"\r\n\r\n";
                }
                if(changeCount>=totalCommits)break;
                if(page>=(totalCommits+99)/100)throw std::runtime_error("GitHub returned fewer commits than its reported total; the update details are incomplete.");
            }
            if(changeCount!=totalCommits)throw std::runtime_error("The complete update history could not be verified; update details are incomplete.");
            std::wstring message=L"An update is available.\r\n\r\nInstalled: v"+installedVersion+L"\r\nAvailable: v"+version+L"\r\nChanges since installed commit ("+std::to_wstring(changeCount)+L" commits):\r\n\r\n"+allChanges+L"\r\nRelease summary:\r\n"+(notes.empty()?L"No separate release summary.":notes)+L"\r\n\r\nSHA-256 verification will be performed before installation.\r\n\r\nDownload and install it now?";
            if(show_update_prompt(hwnd,message)!=UPDATE_PROMPT_YES){update_status(hwnd,L"Update cancelled.");return;}
            wchar_t exe[MAX_PATH]{};if(!GetModuleFileNameW(nullptr,exe,MAX_PATH))throw std::runtime_error("Could not locate the installed executable.");
            wchar_t tempExe[MAX_PATH]{};GetTempFileNameW(tempDir,L"cpu",0,tempExe);DeleteFileW(tempExe);std::wstring staged=tempExe;staged+=L".exe";
            if(!download_url(asset,staged)){DeleteFileW(staged.c_str());throw std::runtime_error("Could not download the Windows update.");}
            std::wstring actual;if(!sha256_file(staged,actual)||_wcsicmp(actual.c_str(),expected.c_str())!=0){DeleteFileW(staged.c_str());throw std::runtime_error("The downloaded executable failed SHA-256 verification.");}
            WIN32_FILE_ATTRIBUTE_DATA info{};if(!GetFileAttributesExW(staged.c_str(),GetFileExInfoStandard,&info)||((ULONGLONG)info.nFileSizeHigh<<32|info.nFileSizeLow)<100000){DeleteFileW(staged.c_str());throw std::runtime_error("The downloaded executable is unexpectedly small.");}
            std::wstring args=L"\""+staged+L"\" --apply-update \""+staged+L"\" \""+std::wstring(exe)+L"\" "+std::to_wstring(GetCurrentProcessId());
            STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
            if(!CreateProcessW(staged.c_str(),args.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){DeleteFileW(staged.c_str());throw std::runtime_error("Could not launch the update installer.");}
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);update_status(hwnd,L"Update verified. Restarting CPUSim...");PostMessageW(hwnd,WM_CLOSE,0,0);
        }catch(const std::exception& e){
            std::wstring msg(e.what(),e.what()+strlen(e.what()));MessageBoxW(hwnd,msg.c_str(),L"CPUSim Update Error",MB_OK|MB_ICONERROR);update_status(hwnd,L"Update check failed.");
        }
    }).detach();
}
bool load_demo(HWND hwnd){
    app->running=false;history_record(app);
    bool ok=false;
    {
        std::lock_guard<std::mutex> lock(app->sim_mutex);
        ok=cs_load_builtin_demo(&app->sim)!=0;
        if(ok)cs_render_snapshot_capture(&app->sim,&app->snapshot);
    }
    app->demo_loaded=ok;
    if(ok){app->selected_gate=-1;std::fill(app->selected_gates,app->selected_gates+CS_MAX_GATES,false);app->connection_source=-1;}
    set_status(app,ok?L"Built-in demo loaded: A/B toggles, C pulse, AND/OR logic and output.":L"Could not construct the built-in demo.");
    InvalidateRect(hwnd,nullptr,FALSE);
    return ok;
}
void choose_file(HWND hwnd,bool save){
    wchar_t path[MAX_PATH]={};OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=hwnd;ofn.lpstrFile=path;ofn.nMaxFile=MAX_PATH;
    ofn.lpstrFilter=L"CPUSim project (*.cps)\0*.cps\0All files (*.*)\0*.*\0";ofn.nFilterIndex=1;ofn.lpstrDefExt=L"cps";ofn.Flags=OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(!(save?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn)))return;
    char utf8[MAX_PATH*4]={};WideCharToMultiByte(CP_UTF8,0,path,-1,utf8,sizeof(utf8),nullptr,nullptr);
    if(!save)history_record(app);bool ok=false;{std::lock_guard<std::mutex> lock(app->sim_mutex);ok=save?cs_save(&app->sim,utf8):cs_load(&app->sim,utf8);cs_render_snapshot_capture(&app->sim,&app->snapshot);}
    if(ok&&!save){app->selected_gate=-1;std::fill(app->selected_gates,app->selected_gates+CS_MAX_GATES,false);app->connection_source=-1;}set_status(app,ok?(save?L"Project saved.":L"Project loaded."):L"Project operation failed.");InvalidateRect(hwnd,nullptr,FALSE);
}
void preset(HWND hwnd,int p){
    app->preset=p;
    RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);

    /* These are presentation profiles, not emulators. The simulator,
       event loop and rendering backend remain native Windows. Only the target
       platform's drawable viewport dimensions change here. */
    int android_base_w=app->android_foldable?(app->android_unfolded?(app->android_foldable_square?640:600):320):(app->android_square?600:(app->android_tablet?480:320));
    int android_base_h=app->android_foldable?640:(app->android_square?600:(app->android_tablet?768:640));
    bool android_preview=p==2||p==3||p==4||p==5;
    int client_w=p==1?480:android_preview?(app->android_rotated?android_base_h:android_base_w):800;
    int client_h=p==1?272:android_preview?(app->android_rotated?android_base_w:android_base_h):560;
    RECT outer{0,0,client_w,client_h};
    DWORD style=(DWORD)GetWindowLongPtrW(hwnd,GWL_STYLE);
    DWORD ex_style=(DWORD)GetWindowLongPtrW(hwnd,GWL_EXSTYLE);

    /* Device previews keep their target viewport instead of allowing a
       desktop-style resize to turn the Android profile into an arbitrary,
       excessively tall window. Desktop mode restores normal resizing. */
    if(p==0) {
        style|=WS_THICKFRAME|WS_MAXIMIZEBOX;
    } else if(android_preview) {
        /* Android previews are freely resizable, but WM_SIZING constrains
           the drawable area to the selected device aspect ratio. */
        style|=WS_THICKFRAME;
        style&=~WS_MAXIMIZEBOX;
    } else {
        style&=~(WS_THICKFRAME|WS_MAXIMIZEBOX);
    }
    SetWindowLongPtrW(hwnd,GWL_STYLE,(LONG_PTR)style);
    SetWindowPos(hwnd,nullptr,0,0,0,0,
                 SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);

    AdjustWindowRectEx(&outer,style,GetMenu(hwnd)!=nullptr,ex_style);
    int w=outer.right-outer.left,h=outer.bottom-outer.top;

    /* Fit only when the real device-sized preview cannot fit on this desktop.
       Keep the platform aspect ratio exact when reducing it. */
    double scale=std::min({1.0,(double)(work.right-work.left-40)/w,
                            (double)(work.bottom-work.top-80)/h});
    if(scale<1.0){w=(int)std::lround(w*scale);h=(int)std::lround(h*scale);}
    SetWindowPos(hwnd,nullptr,work.left+20,work.top+20,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
    std::wstring preview_status=L"Desktop preview: resizable";
    if(p==1) preview_status=L"PSP preview: 480 x 272 client display";
    else if(android_preview&&app->android_foldable){
        int display_w=app->android_rotated?android_base_h:android_base_w;
        int display_h=app->android_rotated?android_base_w:android_base_h;
        const wchar_t* profile=app->android_unfolded?(app->android_foldable_square?L"square":L"rectangular"):L"folded";
        preview_status=L"Android foldable "+std::wstring(profile)+L": "+std::to_wstring(display_w)+L" x "+std::to_wstring(display_h);
    }else if(android_preview&&app->android_square) preview_status=L"Android square tablet preview: 600 x 600 (square resize)";
    else if(android_preview&&app->android_tablet) preview_status=app->android_rotated?L"Android tablet preview: 768 x 480 landscape (aspect-ratio resize)":L"Android tablet preview: 480 x 768 portrait (aspect-ratio resize)";
    else if(android_preview) preview_status=app->android_rotated?L"Android phone preview: 640 x 320 landscape (aspect-ratio resize)":L"Android phone preview: 320 x 640 portrait (aspect-ratio resize)";
    set_status(app,preview_status);
}
int canvas_x(const App* a,int world){return 80+(int)std::lround(world*2.0*a->zoom)-a->view_x;}
int canvas_y(const App* a,int world){return TOOLBAR_H+45+(int)std::lround(world*2.0*a->zoom)-a->view_y;}
POINT zoom_selection_anchor(HWND hwnd){
    RECT client{};GetClientRect(hwnd,&client);
    /* The PSP-style selector is the active canvas pointer, not the selected
       circuit object. Prefer that stable navigation position so zoom follows
       the selector just as it does on the PSP D-pad-controlled canvas. */
    if(app->last_canvas_pointer_valid&&app->last_canvas_pointer.x>=0&&
       app->last_canvas_pointer.x<client.right&&
       app->last_canvas_pointer.y>=TOOLBAR_H&&
       app->last_canvas_pointer.y<client.bottom-STATUS_H)
        return app->last_canvas_pointer;

    /* With no active selector position, use the current selection as a
       useful fallback before falling back to the viewport centre. */
    CsRenderSnapshot snap{};{std::lock_guard<std::mutex> lock(app->sim_mutex);snap=app->snapshot;}

    double sx=0,sy=0;int count=0;
    for(int i=0;i<snap.gate_count;i++)if(app->selected_gates[i]||i==app->selected_gate){
        sx+=canvas_x(app,snap.gates[i].x);sy+=canvas_y(app,snap.gates[i].y);count++;
    }
    if(count)return {(int)std::lround(sx/count),(int)std::lround(sy/count)};
    if(app->selected_wire>=0&&app->selected_wire<snap.wire_count){
        CsWireRoute route{};if(cs_wire_route(&snap,app->selected_wire,&route)&&route.count){
            const int mid=route.count/2;
            return {canvas_x(app,route.points[mid].x),canvas_y(app,route.points[mid].y)};
        }
    }
    return {client.right/2,(TOOLBAR_H+client.bottom-STATUS_H)/2};
}
void zoom_at(HWND hwnd,double factor,POINT anchor){
    const double old_zoom=app->zoom;
    const double new_zoom=std::clamp(old_zoom*factor,0.25,3.0);
    if(std::abs(new_zoom-old_zoom)<1e-9)return;
    /* Preserve the world coordinate under the chosen screen anchor. */
    const double world_x=(anchor.x-80.0+app->view_x)/(2.0*old_zoom);
    const double world_y=(anchor.y-TOOLBAR_H-45.0+app->view_y)/(2.0*old_zoom);
    app->zoom=new_zoom;
    app->view_x=(int)std::lround(80.0+world_x*2.0*new_zoom-anchor.x);
    app->view_y=(int)std::lround(TOOLBAR_H+45.0+world_y*2.0*new_zoom-anchor.y);
    app->view_x=std::clamp(app->view_x,-4096,8192);
    app->view_y=std::clamp(app->view_y,-4096,8192);
    SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_POS;
    si.nPos=app->view_x;SetScrollInfo(hwnd,SB_HORZ,&si,TRUE);
    si.nPos=app->view_y;SetScrollInfo(hwnd,SB_VERT,&si,TRUE);
    InvalidateRect(hwnd,nullptr,FALSE);
}
void zoom_to_selection_or_center(HWND hwnd,double factor){
    zoom_at(hwnd,factor,zoom_selection_anchor(hwnd));
}
bool rect_intersects(const RECT& a,const RECT& b){return a.left<b.right&&a.right>b.left&&a.top<b.bottom&&a.bottom>b.top;}
int gate_hit_radius_x(const App* a){return std::max(18,(int)std::lround(34*a->zoom));}
int gate_hit_radius_y(const App* a){return std::max(14,(int)std::lround(22*a->zoom));}
int gate_input_count(const CsGate& g){
    switch(g.type){case CS_AND:case CS_OR:case CS_XOR:case CS_NAND:case CS_NOR:return 2;case CS_NOT:case CS_OUTPUT:return 1;case CS_CUSTOM:return 2;default:return 0;}
}
bool gate_has_output(const CsGate& g){return g.type!=CS_OUTPUT;}
POINT gate_input_pin(const App* a,const CsGate& g,int input){
    int x=canvas_x(a,g.x)-(int)std::lround(CS_UI_GATE_HALF_WIDTH*a->zoom);
    int y=canvas_y(a,g.y);
    /* cs_wire_route offsets two-input destinations by 12 world units.
       World coordinates are rendered at 2x, so the visible socket is 24px
       from the gate centre at 1x zoom. Keep hit testing and drawing on that
       exact same anchor. */
    if(gate_input_count(g)>1)y+=(input==0?-1:1)*std::max(6,(int)std::lround(CS_UI_GRID_SPACING*a->zoom));
    return {x,y};
}
POINT gate_output_pin(const App* a,const CsGate& g){
    return {canvas_x(a,g.x)+(int)std::lround(CS_UI_GATE_HALF_WIDTH*a->zoom),canvas_y(a,g.y)};
}
bool find_input_pin(App* a,const CsRenderSnapshot& snap,int x,int y,int& gate,int& input){
    const double hit_radius=std::clamp(18.0/a->zoom,8.0,22.0);
    const double hit_radius_squared=hit_radius*hit_radius;
    double best=hit_radius_squared;gate=-1;input=-1;
    for(int i=0;i<snap.gate_count;i++)for(int p=0;p<gate_input_count(snap.gates[i]);p++){
        POINT q=gate_input_pin(a,snap.gates[i],p);double dx=x-q.x,dy=y-q.y,d=dx*dx+dy*dy;
        if(d<best){best=d;gate=i;input=p;}
    }
    return gate>=0&&best<=hit_radius_squared;
}
bool find_output_pin(App* a,const CsRenderSnapshot& snap,int x,int y,int& gate){
    double best=784.0;gate=-1;
    for(int i=0;i<snap.gate_count;i++)if(gate_has_output(snap.gates[i])){
        POINT q=gate_output_pin(a,snap.gates[i]);double dx=x-q.x,dy=y-q.y,d=dx*dx+dy*dy;
        if(d<best){best=d;gate=i;}
    }
    return gate>=0&&best<=784.0;
}
double segment_distance_squared(double x,double y,double ax,double ay,double bx,double by){
    double dx=bx-ax,dy=by-ay,len=dx*dx+dy*dy;
    double u=len?std::clamp(((x-ax)*dx+(y-ay)*dy)/len,0.0,1.0):0.0;
    double ex=x-(ax+u*dx),ey=y-(ay+u*dy);
    return ex*ex+ey*ey;
}
double wire_distance_squared(const App* a,const CsRenderSnapshot& snap,const CsWire& w,int x,int y){
    int index=-1;for(int i=0;i<snap.wire_count;i++)if(&snap.wires[i]==&w){index=i;break;}
    if(index<0)return 1e30;CsWireRoute route{};if(!cs_wire_route(&snap,index,&route)||route.count<2)return 1e30;
    double best=1e30;for(int i=1;i<route.count;i++){
        POINT p0{canvas_x(a,route.points[i-1].x),canvas_y(a,route.points[i-1].y)};
        POINT p1{canvas_x(a,route.points[i].x),canvas_y(a,route.points[i].y)};
        best=std::min(best,segment_distance_squared(x,y,p0.x,p0.y,p1.x,p1.y));
    }return best;
}

/* Build a temporary candidate edge and ask the simulator's own A* router for
   its path. The preview therefore uses the same endpoint anchors, obstacle
   avoidance and bend decisions as the committed wire. If the pointer is not
   over a socket, a temporary destination gate places its input pin at cursor. */
bool preview_wire_route(const App* a,CsRenderSnapshot& snap,int source,int target,int input,
                        POINT cursor,bool cursor_endpoint,CsWireRoute& route){
    if(source<0||source>=snap.gate_count||snap.wire_count<0)return false;
    const int old_gate_count=snap.gate_count,old_wire_count=snap.wire_count;
    CsWire saved_wire{};
    int wire_index=old_wire_count;
    if(wire_index>=CS_MAX_WIRES)wire_index=CS_MAX_WIRES-1;
    saved_wire=snap.wires[wire_index];
    int destination=target;
    if(cursor_endpoint){
        if(old_gate_count>=CS_MAX_GATES)return false;
        const double z=std::max(0.0001,a->zoom);
        int wx=(int)std::lround((cursor.x-80+a->view_x)/(2.0*z));
        int wy=(int)std::lround((cursor.y-TOOLBAR_H-45+a->view_y)/(2.0*z));
        CsGate ghost{};
        ghost.type=CS_AND;
        ghost.x=(int16_t)std::clamp(wx+18,-32768,32767);
        ghost.y=(int16_t)std::clamp(wy+12,-32768,32767);
        destination=old_gate_count;
        snap.gates[destination]=ghost;
        snap.gate_count=old_gate_count+1;
        input=0;
    }
    if(destination<0||destination>=snap.gate_count||destination==source||
       input<0||input>1){
        snap.gate_count=old_gate_count;
        return false;
    }
    snap.wires[wire_index].from=(int16_t)source;
    snap.wires[wire_index].to=(int16_t)destination;
    snap.wires[wire_index].input=(int8_t)input;
    snap.wire_count=std::max(old_wire_count,wire_index+1);
    const bool ok=cs_wire_route(&snap,wire_index,&route)!=0;
    snap.gate_count=old_gate_count;
    snap.wire_count=old_wire_count;
    snap.wires[wire_index]=saved_wire;
    return ok;
}
void draw_preview_wire(HDC dc,const App* a,CsRenderSnapshot& snap,int source,int target,int input,
                       POINT cursor,bool cursor_endpoint,COLORREF color,int pen_width,int pen_style){
    CsWireRoute route{};
    if(!preview_wire_route(a,snap,source,target,input,cursor,cursor_endpoint,route)||route.count<2)return;
    HPEN pen=CreatePen(pen_style,std::max(1,pen_width),color);
    HGDIOBJ old=SelectObject(dc,pen);
    POINT p{canvas_x(a,route.points[0].x),canvas_y(a,route.points[0].y)};
    MoveToEx(dc,p.x,p.y,nullptr);
    for(int i=1;i<route.count;i++){
        p={canvas_x(a,route.points[i].x),canvas_y(a,route.points[i].y)};
        LineTo(dc,p.x,p.y);
    }
    SelectObject(dc,old);
    DeleteObject(pen);
}

void fit_view(HWND hwnd){CsRenderSnapshot snap{};{std::lock_guard<std::mutex> l(app->sim_mutex);snap=app->snapshot;}RECT r{};GetClientRect(hwnd,&r);if(snap.gate_count<=0){app->zoom=1.0;app->view_x=app->view_y=0;}else{int minx=32767,miny=32767,maxx=-32768,maxy=-32768;for(int i=0;i<snap.gate_count;i++){minx=std::min(minx,(int)snap.gates[i].x);miny=std::min(miny,(int)snap.gates[i].y);maxx=std::max(maxx,(int)snap.gates[i].x);maxy=std::max(maxy,(int)snap.gates[i].y);}double w=std::max(1,(maxx-minx)*2+80),h=std::max(1,(maxy-miny)*2+64);app->zoom=std::clamp(std::min((r.right-100)/w,(r.bottom-TOOLBAR_H-STATUS_H-90)/h),0.25,3.0);app->view_x=std::max(0,(int)std::lround(80+(minx+maxx)*app->zoom-r.right/2.0));app->view_y=std::max(0,(int)std::lround(TOOLBAR_H+45+(miny+maxy)*app->zoom-(TOOLBAR_H+(r.bottom-STATUS_H))/2.0));}InvalidateRect(hwnd,nullptr,FALSE);}
void render(HWND hwnd,HDC dc){
    RECT client{};GetClientRect(hwnd,&client);fill(dc,client,rgb(CS_UI_CANVAS_R,CS_UI_CANVAS_G,CS_UI_CANVAS_B));
    RECT canvas{0,TOOLBAR_H,client.right,client.bottom-STATUS_H};fill(dc,canvas,rgb(CS_UI_CANVAS_R,CS_UI_CANVAS_G,CS_UI_CANVAS_B));
    /* Keep the entire circuit layer inside the canvas. Components and wires may
       extend beyond their world-space centres, but must never paint over chrome. */
    int canvas_dc_state=SaveDC(dc);
    IntersectClipRect(dc,canvas.left,canvas.top,canvas.right,canvas.bottom);
    HPEN grid=CreatePen(PS_SOLID,1,rgb(CS_UI_GRID_R,CS_UI_GRID_G,CS_UI_GRID_B));HGDIOBJ old=SelectObject(dc,grid);
    int grid_step=std::max(12,(int)std::lround(CS_UI_GRID_SPACING*app->zoom));for(int x=(80-app->view_x%grid_step+grid_step)%grid_step;x<client.right;x+=grid_step){MoveToEx(dc,x,TOOLBAR_H,nullptr);LineTo(dc,x,client.bottom-STATUS_H);}
    for(int y=TOOLBAR_H+(45-app->view_y%grid_step+grid_step)%grid_step;y<client.bottom-STATUS_H;y+=grid_step){MoveToEx(dc,0,y,nullptr);LineTo(dc,client.right,y);}
    SelectObject(dc,old);DeleteObject(grid);

    CsRenderSnapshot snap{};{std::lock_guard<std::mutex> lock(app->sim_mutex);snap=app->snapshot;}
    if(app->vector_canvas){app->vector_dc=dc;cs_vector_set_transform(app->vector_canvas,(float)(2*app->zoom),0,0,(float)(2*app->zoom),(float)(80-app->view_x),(float)(TOOLBAR_H+45-app->view_y));cs_vector_begin(app->vector_canvas);}
    POINT points[CS_MAX_GATES]{};
    for(int i=0;i<snap.gate_count;i++)points[i]={canvas_x(app,snap.gates[i].x),canvas_y(app,snap.gates[i].y)};
    /* Commentary groups are visual annotations only: they never alter logic. */
    for(int gi=0;gi<snap.group_count;gi++)if(snap.groups[gi].active&&snap.group_bounds_valid[gi]){
        int l=canvas_x(app,snap.group_bounds[gi][0])-12, t=canvas_y(app,snap.group_bounds[gi][1])-12;
        int r=canvas_x(app,snap.group_bounds[gi][2])+12, b=canvas_y(app,snap.group_bounds[gi][3])+12;
        if(!rect_intersects(RECT{l,t,r,b},canvas))continue;
        HPEN pen=CreatePen(PS_SOLID,std::max(1,(int)std::lround(2*app->zoom)),rgb(105,145,180));
        HGDIOBJ oldPen=SelectObject(dc,pen);HGDIOBJ oldBrush=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
        RoundRect(dc,l,t,r,b,12,12);
        SelectObject(dc,oldPen);SelectObject(dc,oldBrush);DeleteObject(pen);
        wchar_t title[CS_NAME+8]{};for(int q=0;q<CS_NAME&&snap.groups[gi].name[q];q++)title[q]=(unsigned char)snap.groups[gi].name[q];
        RECT tag{l+8,t-9,l+std::max(80,110),t+13};fill(dc,tag,rgb(17,24,32));SetBkMode(dc,TRANSPARENT);SetTextColor(dc,rgb(170,205,230));DrawTextW(dc,title,-1,&tag,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    }
    for(int i=0;i<snap.wire_count;i++){
        const CsWire& w=snap.wires[i];int f=w.from,t=w.to;
        if(f>=0&&f<snap.gate_count&&t>=0&&t<snap.gate_count){
            bool input_highlight=(w.to==app->highlighted_input_gate&&w.input==app->highlighted_input_index);
            bool being_rewired=app->input_rewire_active&&w.from==app->input_rewire_original.from&&w.to==app->input_rewire_original.to&&w.input==app->input_rewire_original.input;
            if(being_rewired)continue;
            CsWireRoute route{};if(!cs_wire_route(&snap,i,&route)||route.count<2)continue;
            int min_x=INT_MAX,min_y=INT_MAX,max_x=INT_MIN,max_y=INT_MIN;
            for(int ri=0;ri<route.count;ri++){int x=canvas_x(app,route.points[ri].x),y=canvas_y(app,route.points[ri].y);min_x=std::min(min_x,x);min_y=std::min(min_y,y);max_x=std::max(max_x,x);max_y=std::max(max_y,y);}
            const int margin=(i==app->selected_wire||input_highlight)?5:2;
            if(!rect_intersects(RECT{min_x-margin,min_y-margin,max_x+margin+1,max_y+margin+1},canvas))continue;
            COLORREF signal=(i==app->selected_wire)?rgb(255,245,125):input_highlight?rgb(CS_UI_TRACE_DOWN_R,CS_UI_TRACE_DOWN_G,CS_UI_TRACE_DOWN_B):(snap.gates[f].value?rgb(CS_UI_SIGNAL_HIGH_R,CS_UI_SIGNAL_HIGH_G,CS_UI_SIGNAL_HIGH_B):rgb(CS_UI_SIGNAL_LOW_R,CS_UI_SIGNAL_LOW_G,CS_UI_SIGNAL_LOW_B));
            if(app->vector_canvas){
                CsVec2 path[CS_MAX_WIRE_ROUTE_POINTS];for(int ri=0;ri<route.count;ri++)path[ri]={(float)route.points[ri].x,(float)route.points[ri].y};
                cs_vector_polyline(app->vector_canvas,path,(uint32_t)route.count,vector_color(signal),(float)margin/(2.0f*(float)app->zoom));
            }else{
                HPEN wire=CreatePen(PS_SOLID,margin,signal);old=SelectObject(dc,wire);
                POINT q{canvas_x(app,route.points[0].x),canvas_y(app,route.points[0].y)};MoveToEx(dc,q.x,q.y,nullptr);
                for(int ri=1;ri<route.count;ri++){q={canvas_x(app,route.points[ri].x),canvas_y(app,route.points[ri].y)};LineTo(dc,q.x,q.y);}
                SelectObject(dc,old);DeleteObject(wire);
            }
        }
    }
    const COLORREF colors[]={rgb(40,115,190),rgb(45,155,105),rgb(120,85,180),rgb(195,115,35),rgb(170,145,45),rgb(180,75,75),rgb(85,100,180),rgb(35,135,130),rgb(65,125,145),rgb(90,100,110)};
    bool gate_visible[CS_MAX_GATES]{};
    const int gate_half_w=std::max(1,(int)std::lround(CS_UI_GATE_HALF_WIDTH*app->zoom));
    const int gate_half_h=std::max(1,(int)std::lround(CS_UI_GATE_HALF_HEIGHT*app->zoom));
    for(int i=0;i<snap.gate_count;i++){
        RECT bounds{points[i].x-gate_half_w-12,points[i].y-gate_half_h-12,points[i].x+gate_half_w+13,points[i].y+gate_half_h+13};
        gate_visible[i]=rect_intersects(bounds,canvas);
        if(!gate_visible[i])continue;
        const CsGate& g=snap.gates[i];int type=std::clamp((int)g.type,0,9);
        int halfw=gate_half_w,halfh=gate_half_h;RECT box{points[i].x-halfw,points[i].y-halfh,points[i].x+halfw,points[i].y+halfh};
        COLORREF face=g.value?rgb(34,145,91):colors[type];
        COLORREF outline=(app->selected_gates[i]||i==app->selected_gate)?rgb(255,215,75):(g.value?rgb(155,255,205):rgb(125,145,165));
        if(app->vector_canvas){
            CsVectorStyle style{vector_color(outline),vector_color(face),(float)((app->selected_gates[i]||i==app->selected_gate)?3:(g.value?2:1))/(2.0f*(float)app->zoom),1};
            cs_vector_rect(app->vector_canvas,{(float)g.x-18.0f,(float)g.y-6.0f,36.0f,12.0f},style);
        }else{
            HBRUSH b=CreateSolidBrush(face);HPEN p=CreatePen(PS_SOLID,(app->selected_gates[i]||i==app->selected_gate)?3:(g.value?2:1),outline);
            old=SelectObject(dc,p);HGDIOBJ ob=SelectObject(dc,b);RoundRect(dc,box.left,box.top,box.right,box.bottom,9,9);
            SelectObject(dc,old);SelectObject(dc,ob);DeleteObject(p);DeleteObject(b);
        }
        wchar_t label[CS_NAME+12]{};for(int q=0;q<CS_NAME&&g.name[q];q++)label[q]=(unsigned char)g.name[q];
        if(g.type==CS_INPUT){size_t n=std::wcslen(label);std::swprintf(label+n,sizeof(label)/sizeof(label[0])-n,L" [%ls]",g.input_mode==CS_INPUT_PULSE?L"P":L"T");}if(!label[0])std::swprintf(label,sizeof(label)/sizeof(label[0]),L"%d",type);
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));DrawTextW(dc,label,-1,&box,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    }
    /* Draw sockets after every component so neighbouring chips cannot cover them. */
    auto draw_node_pin=[&](POINT q,COLORREF color,bool /*highlighted*/){
        int radius=std::max(5,(int)std::lround(CS_UI_PIN_RADIUS*app->zoom));
        /* Do not draw the offset yellow halo around highlighted inputs. The
           selected wire itself carries the highlight, and the extra ellipse
           can appear misaligned with the pin at non-integer zoom levels. */
        if(app->vector_canvas){
            CsVectorStyle outer{vector_color(rgb(235,242,250)),vector_color(rgb(12,18,26)),1.0f/(float)app->zoom,1};
            CsVectorStyle inner{vector_color(rgb(18,25,34)),vector_color(color),0.5f/(float)app->zoom,1};
            CsVec2 center{(float)((q.x-(80-app->view_x))/(2.0*app->zoom)),(float)((q.y-(TOOLBAR_H+45-app->view_y))/(2.0*app->zoom))};
            cs_vector_circle(app->vector_canvas,center,(float)(radius+1)/(2.0f*(float)app->zoom),outer);
            cs_vector_circle(app->vector_canvas,center,(float)std::max(1,radius-2)/(2.0f*(float)app->zoom),inner);
        }else{
            HBRUSH outer=CreateSolidBrush(rgb(12,18,26));HPEN outline=CreatePen(PS_SOLID,2,rgb(235,242,250));
            HGDIOBJ ob=SelectObject(dc,outer),op=SelectObject(dc,outline);
            Ellipse(dc,q.x-radius-1,q.y-radius-1,q.x+radius+1,q.y+radius+1);
            SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(outer);DeleteObject(outline);
            HBRUSH inner=CreateSolidBrush(color);HPEN edge=CreatePen(PS_SOLID,1,rgb(18,25,34));
            ob=SelectObject(dc,inner);op=SelectObject(dc,edge);
            Ellipse(dc,q.x-radius+2,q.y-radius+2,q.x+radius-2,q.y+radius-2);
            SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(inner);DeleteObject(edge);
        }
    };
    for(int i=0;i<snap.gate_count;i++)if(gate_visible[i]){
        const CsGate& g=snap.gates[i];
        for(int pin=0;pin<gate_input_count(g);pin++)draw_node_pin(gate_input_pin(app,g,pin),rgb(CS_UI_INPUT_PIN_R,CS_UI_INPUT_PIN_G,CS_UI_INPUT_PIN_B),app->highlighted_input_gate==i&&app->highlighted_input_index==pin);
        if(gate_has_output(g))draw_node_pin(gate_output_pin(app,g),rgb(CS_UI_OUTPUT_PIN_R,CS_UI_OUTPUT_PIN_G,CS_UI_OUTPUT_PIN_B),false);
    }
    if(app->input_rewire_active&&app->input_rewire_original.from>=0&&app->input_rewire_original.from<snap.gate_count){
        /* Dragging a connected blue input is the inverse gesture of dragging its
           orange source: keep the source visibly grabbed and preview its wire
           toward the pointer instead of leaving the existing wire looking idle. */
        draw_preview_wire(dc,app,snap,app->input_rewire_original.from,
                          app->input_rewire_target,app->input_rewire_target_input,
                          app->input_rewire_cursor,app->input_rewire_target<0,
                          rgb(255,178,65),std::max(3,(int)std::lround(3*app->zoom)),PS_SOLID);
        int source_radius=std::max(9,(int)std::lround(10*app->zoom));
        HPEN halo=CreatePen(PS_SOLID,std::max(2,(int)std::lround(3*app->zoom)),rgb(255,220,145));
        HBRUSH clear=(HBRUSH)GetStockObject(HOLLOW_BRUSH);op=SelectObject(dc,halo);HGDIOBJ ob=SelectObject(dc,clear);
        Ellipse(dc,start.x-source_radius,start.y-source_radius,start.x+source_radius,start.y+source_radius);
        SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(halo);
        if(app->input_rewire_target>=0&&app->input_rewire_target<snap.gate_count){
            POINT target=gate_input_pin(app,snap.gates[app->input_rewire_target],app->input_rewire_target_input);int r=std::max(8,(int)std::lround(9*app->zoom));
            HBRUSH h=CreateSolidBrush(rgb(90,220,160));HPEN edge=CreatePen(PS_SOLID,2,rgb(235,255,245));
            ob=SelectObject(dc,h);op=SelectObject(dc,edge);Ellipse(dc,target.x-r,target.y-r,target.x+r,target.y+r);
            SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(h);DeleteObject(edge);
        }
    }
    if(app->connection_drag_active&&app->connection_drag_source>=0&&app->connection_drag_source<snap.gate_count){
        draw_preview_wire(dc,app,snap,app->connection_drag_source,
                          app->connection_drag_target,app->connection_drag_input,
                          app->connection_drag_cursor,app->connection_drag_target<0,
                          rgb(245,190,90),2,PS_DOT);
        if(app->connection_drag_target>=0){POINT q=gate_input_pin(app,snap.gates[app->connection_drag_target],app->connection_drag_input);int r=std::max(5,(int)std::lround(7*app->zoom));HBRUSH h=CreateSolidBrush(rgb(90,220,160));HGDIOBJ ob=SelectObject(dc,h);Ellipse(dc,q.x-r,q.y-r,q.x+r,q.y+r);SelectObject(dc,ob);DeleteObject(h);}
    }
    if(app->vector_canvas)cs_vector_end(app->vector_canvas);
    RestoreDC(dc,canvas_dc_state);
    RECT status{0,client.bottom-STATUS_H,client.right,client.bottom};fill(dc,status,rgb(CS_UI_PANEL_R,CS_UI_PANEL_G,CS_UI_PANEL_B));
    CsMemoryStats mem{};cs_memory_stats_get(&mem);
    wchar_t metrics[512]{};
    const int available_width=std::max(0,(int)client.right-20);
    if(available_width<460){
        std::swprintf(metrics,(sizeof(metrics)/sizeof(metrics[0])),L"T:%llu  %.0f TPS  G:%d W:%d  |  %s",snap.ticks,app->current_tps,snap.gate_count,snap.wire_count,app->status.c_str());
    }else if(available_width<900){
        std::swprintf(metrics,(sizeof(metrics)/sizeof(metrics[0])),L"Ticks: %llu   TPS: %.0f   Gates: %d   Wires: %d   |  %s",snap.ticks,app->current_tps,snap.gate_count,snap.wire_count,app->status.c_str());
    }else{
        std::swprintf(metrics,(sizeof(metrics)/sizeof(metrics[0])),L"Ticks: %llu   TPS: %.0f   Avg TPS: %.0f   Gates: %d   Wires: %d   Memory: %.1f / %.0f MiB (peak %.1f MiB)   |  %s",snap.ticks,app->current_tps,app->average_tps,snap.gate_count,snap.wire_count,mem.current_bytes/1048576.0,mem.limit_bytes/1048576.0,mem.peak_bytes/1048576.0,app->status.c_str());
    }
    HFONT status_font=CreateFontW(-12,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    HGDIOBJ previous_font=SelectObject(dc,status_font);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,rgb(205,215,225));
    RECT metrics_rect{10,client.bottom-26,client.right-8,client.bottom-2};
    DrawTextW(dc,metrics,-1,&metrics_rect,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    SelectObject(dc,previous_font);DeleteObject(status_font);
}
LRESULT CALLBACK gallery_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    static const wchar_t* titles[]={L"Getting started",L"Inputs and pulse controls",L"Wiring and editing",L"Groups and commentary boxes",L"Simulation speed and stepping",L"Debugging and signal tracing",L"Zoom, pan and navigation",L"Undo, redo and clipboard",L"Custom chips and nesting"};
    static const wchar_t* pages[]={
      L"BUILD A CIRCUIT\\r\\n\\r\\n1. Right-click an empty area and choose Add component.\\r\\n2. Add Input, logic gates and Output components.\\r\\n3. Drag an orange output pin to a blue input pin to create a wire.\\r\\n4. Click Run or press Space. Use Step to advance exactly one tick.",
      L"TOGGLE AND PULSE INPUTS\\r\\n\\r\\nToggle inputs keep their selected value until clicked again. Pulse inputs briefly activate and then return low automatically.\\r\\n\\r\\nThe built-in Basic Logic demo has A and B as independent toggle inputs, plus a dedicated C pulse input. Click Pulse C (or the C input) to send a one-tick pulse into the OR gate. The AND gate combines A and B; its output is ORed with C.",
      L"CONNECT AND EDIT\\r\\n\\r\\nDrag an orange output pin to a blue input pin to connect components. Wires route between pins and show live signal state. Select a wire to highlight it; press Delete to disconnect it. Select a wire and drag one of its endpoint handles onto another component to reconnect it.\\r\\n\\r\\nDrag components to move them. Ctrl-click adds or removes components from a multi-selection.",
      L"COMMENTARY BOXES (GROUPS)\\r\\n\\r\\nSelect one or more components, then choose Edit > Group selected components into commentary box. The simulator draws a labelled outline around the components; the group is only an annotation and does not create a chip or change logic.\\r\\n\\r\\nClick a grouped component to select and move the group together. Choose Edit > Ungroup selected component to remove the box.",
      L"RUNNING THE SIMULATION\\r\\n\\r\\nRun continuously with Space or the Run button. Space toggles run/pause. Step advances one tick and pauses continuous execution. Reset clears the simulation state. Reverse one step restores the previous recorded state when available.\\r\\n\\r\\nThe status bar reports ticks, current and average TPS, gate and wire counts, and memory use.",
      L"DEBUGGING\\r\\n\\r\\nRight-click a component to set or remove a breakpoint or watchpoint. Breakpoints stop execution when the gate is evaluated. Watchpoints stop when the watched value changes. Use the signal trace tools to inspect upstream logic and highlighted signal paths.",
      L"NAVIGATION\\r\\n\\r\\nDrag empty canvas space to pan. Use the mouse wheel to scroll and Ctrl+wheel to zoom. The Zoom - and Zoom + buttons adjust scale; Fit view frames the circuit. Press 0 to fit, + or - to zoom. Scrollbars are also available.",
      L"EDITING SAFELY\\r\\n\\r\\nCtrl+Z undoes and Ctrl+Y redoes editor changes. Ctrl+C copies selected components and internal connections; Ctrl+X cuts; Ctrl+V pastes; Ctrl+D duplicates. Ctrl+A selects all. Delete removes the selection. Escape clears selection and pending wire source.",
      L"REUSABLE CUSTOM CHIPS\\r\\n\\r\\nSelect a connected combinational circuit, then open Component library > Create custom chip from selection. The selected circuit becomes a reusable definition and output proxy components are added to the parent circuit. Duplicate selected custom chip creates another instance that shares the immutable definition.\\r\\n\\r\\nChoose Edit selected custom chip to open the copy-on-edit definition editor. Add internal logic components, select two gates and connect them to input A or B, or select a circuit and choose Nest selected circuit to create a nested custom-chip instance. Save commits only this instance; other instances keep their previous definition. External input/output pin counts remain fixed while editing."
    };
    if(msg==WM_CREATE){
      HWND list=CreateWindowExW(WS_EX_CLIENTEDGE,L"LISTBOX",nullptr,WS_CHILD|WS_VISIBLE|LBS_NOTIFY|WS_VSCROLL|LBS_NOINTEGRALHEIGHT,12,12,205,390,hwnd,(HMENU)2001,GetModuleHandleW(nullptr),nullptr);
      for(const wchar_t* title:titles)SendMessageW(list,LB_ADDSTRING,0,(LPARAM)title);
      SendMessageW(list,LB_SETCURSEL,0,0);
      CreateWindowExW(WS_EX_CLIENTEDGE,L"STATIC",pages[0],WS_CHILD|WS_VISIBLE|SS_LEFT,230,12,440,390,hwnd,(HMENU)2002,GetModuleHandleW(nullptr),nullptr);
      CreateWindowW(L"BUTTON",L"Close",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,580,415,90,30,hwnd,(HMENU)IDOK,GetModuleHandleW(nullptr),nullptr);
      return 0;
    }
    if(msg==WM_SIZE){int width=LOWORD(lp),height=HIWORD(lp);HWND list=GetDlgItem(hwnd,2001),page=GetDlgItem(hwnd,2002),close=GetDlgItem(hwnd,IDOK);MoveWindow(list,12,12,205,height-64,TRUE);MoveWindow(page,230,12,std::max(200,width-242),height-64,TRUE);MoveWindow(close,width-102,height-42,90,30,TRUE);return 0;}
    if(msg==WM_COMMAND){if(LOWORD(wp)==2001&&HIWORD(wp)==LBN_SELCHANGE){int index=(int)SendDlgItemMessageW(hwnd,2001,LB_GETCURSEL,0,0);if(index>=0&&index<9)SetWindowTextW(GetDlgItem(hwnd,2002),pages[index]);return 0;}if(LOWORD(wp)==IDOK){DestroyWindow(hwnd);return 0;}}
    if(msg==WM_CLOSE){DestroyWindow(hwnd);return 0;}
    if(msg==WM_NCDESTROY){if(app&&app->gallery_window==hwnd)app->gallery_window=nullptr;}
    return DefWindowProcW(hwnd,msg,wp,lp);
}
HWND rename_edit=nullptr;
int rename_target=-1;
LRESULT CALLBACK rename_proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{
        rename_edit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,16,18,300,26,hwnd,(HMENU)1,GetModuleHandleW(nullptr),nullptr);
        CreateWindowW(L"BUTTON",L"OK",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,154,58,76,28,hwnd,(HMENU)IDOK,GetModuleHandleW(nullptr),nullptr);
        CreateWindowW(L"BUTTON",L"Cancel",WS_CHILD|WS_VISIBLE|WS_TABSTOP,240,58,76,28,hwnd,(HMENU)IDCANCEL,GetModuleHandleW(nullptr),nullptr);
        if(rename_edit){CsRenderSnapshot snap{};{std::lock_guard<std::mutex> lock(app->sim_mutex);snap=app->snapshot;}if(rename_target>=0&&rename_target<snap.gate_count){wchar_t name[CS_NAME]{};MultiByteToWideChar(CP_UTF8,0,snap.gates[rename_target].name,-1,name,CS_NAME);SetWindowTextW(rename_edit,name);}SendMessageW(rename_edit,EM_SETSEL,0,-1);SetFocus(rename_edit);}
        return 0;
    }
    case WM_COMMAND:
        if(LOWORD(wp)==IDOK&&rename_edit&&rename_target>=0){
            wchar_t wide[CS_NAME*2]{};GetWindowTextW(rename_edit,wide,(int)(sizeof(wide)/sizeof(wide[0])));
            char utf8[CS_NAME]{};int bytes=WideCharToMultiByte(CP_UTF8,0,wide,-1,utf8,sizeof(utf8),nullptr,nullptr);
            if(bytes<=0||bytes>CS_NAME){MessageBoxW(hwnd,L"Names must fit within 23 UTF-8 bytes.",L"Rename component",MB_OK|MB_ICONWARNING);return 0;}
            history_record(app);
            {std::lock_guard<std::mutex> lock(app->sim_mutex);if(rename_target<app->sim.gate_count){std::memset(app->sim.gates[rename_target].name,0,CS_NAME);std::memcpy(app->sim.gates[rename_target].name,utf8,(size_t)bytes);cs_render_snapshot_capture(&app->sim,&app->snapshot);}}
            set_status(app,L"Component renamed.");InvalidateRect(app->hwnd,nullptr,FALSE);DestroyWindow(hwnd);return 0;
        }
        if(LOWORD(wp)==IDCANCEL){DestroyWindow(hwnd);return 0;}
        break;
    case WM_CLOSE:DestroyWindow(hwnd);return 0;
    case WM_NCDESTROY:rename_edit=nullptr;rename_target=-1;break;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
void show_rename_dialog(HWND owner,int gate){
    if(gate<0)return;rename_target=gate;
    HWND dialog=CreateWindowExW(WS_EX_DLGMODALFRAME,L"CPUSimRenameDialog",L"Rename component",WS_CAPTION|WS_SYSMENU|WS_POPUP, CW_USEDEFAULT,CW_USEDEFAULT,340,132,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!dialog){rename_target=-1;return;}
    RECT wr{};GetWindowRect(owner,&wr);SetWindowPos(dialog,nullptr,wr.left+(wr.right-wr.left-340)/2,wr.top+(wr.bottom-wr.top-132)/2,340,132,SWP_NOZORDER|SWP_SHOWWINDOW);
    EnableWindow(owner,FALSE);SetFocus(rename_edit);
    MSG message{};while(IsWindow(dialog)&&GetMessageW(&message,nullptr,0,0)>0){if(!IsDialogMessageW(dialog,&message)){TranslateMessage(&message);DispatchMessageW(&message);}}
    EnableWindow(owner,TRUE);SetForegroundWindow(owner);
}
void show_feature_gallery(HWND owner){
    if(app->gallery_window&&IsWindow(app->gallery_window)){ShowWindow(app->gallery_window,SW_SHOW);SetForegroundWindow(app->gallery_window);return;}
    app->gallery_window=CreateWindowExW(WS_EX_DLGMODALFRAME,L"CPUSimFeatureGallery",L"CPUSim Feature Gallery and Tutorials",WS_OVERLAPPEDWINDOW|WS_VISIBLE,CW_USEDEFAULT,CW_USEDEFAULT,710,510,owner,nullptr,GetModuleHandleW(nullptr),nullptr);
}
HMENU make_menu();
void show_context_menu(HWND hwnd,POINT screen){
    POINT client=screen;ScreenToClient(hwnd,&client);app->context_input=-1;app->context_gate=-1;
    app->placement_x=std::clamp((int)std::lround((client.x-80+app->view_x)/(2.0*app->zoom)),-32768,32767);
    app->placement_y=std::clamp((int)std::lround((client.y-45+app->view_y)/(2.0*app->zoom)),-32768,32767);
    app->placement_from_context=true;
    CsRenderSnapshot hit{};{std::lock_guard<std::mutex> lock(app->sim_mutex);hit=app->snapshot;}
    for(int i=0;i<hit.gate_count;i++){int gx=canvas_x(app,hit.gates[i].x),gy=canvas_y(app,hit.gates[i].y);if(abs(client.x-gx)<=gate_hit_radius_x(app)&&abs(client.y-gy)<=gate_hit_radius_y(app)){app->context_gate=i;if(hit.gates[i].type==CS_INPUT)app->context_input=i;break;}}
    HMENU menu=make_menu();if(!menu)return;
    /* Keep selection-specific commands grouped in their own cascading section. */
    if(app->context_gate>=0){
        HMENU component=CreatePopupMenu();
        if(app->context_input>=0)AppendMenuW(component,MF_STRING,ID_INPUT_MODE,hit.gates[app->context_input].input_mode==CS_INPUT_PULSE?L"Change input to Toggle":L"Change input to Pulse");
        AppendMenuW(component,MF_STRING,ID_RENAME,L"Rename component...");
        AppendMenuW(component,MF_STRING,ID_BREAKPOINT,hit.breakpoints[app->context_gate]?L"Remove breakpoint":L"Set breakpoint");
        AppendMenuW(component,MF_STRING,ID_WATCHPOINT,hit.watchpoints[app->context_gate]?L"Remove watchpoint":L"Set watchpoint");
        InsertMenuW(menu,0,MF_BYPOSITION|MF_POPUP,(UINT_PTR)component,L"Selected component  >");
    }
    SetForegroundWindow(hwnd);
    UINT command=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,screen.x,screen.y,0,hwnd,nullptr);
    DestroyMenu(menu);
    if(command)SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(command,0),0);
    if(command<ID_ADD_INPUT||command>ID_ADD_CLOCK)app->placement_from_context=false;
}
int touch_slot(UINT32 id){
    for(int i=0;i<2;i++)if(app->touch[i].active&&app->touch[i].id==id)return i;
    return -1;
}
void finish_touch_gesture(HWND hwnd){
    auto& a=app->touch[0];auto& b=app->touch[1];
    if(a.active||b.active||!app->touch_context_candidate)return;
    app->touch_context_candidate=false;
    DWORD elapsed=GetTickCount()-std::min(a.started,b.started);
    if(!a.moved&&!b.moved&&elapsed<=500){
        POINT p{(a.start.x+b.start.x)/2,(a.start.y+b.start.y)/2};
        show_context_menu(hwnd,p);
    }
}

constexpr int CHIP_LIST=2101,CHIP_TYPE=2102,CHIP_PIN=2103,CHIP_ADD=2104,CHIP_CONNECT=2105,CHIP_NEST=2106,CHIP_SAVE=2107,CHIP_CANCEL=2108,CHIP_STATUS=2109;
struct ChipEditorState { App* owner=nullptr; int instance=-1; std::unique_ptr<CsSim> definition; bool saved=false; HWND list=nullptr,status=nullptr,type=nullptr,pin=nullptr; };
void chip_editor_refresh(ChipEditorState* state){
    if(!state||!state->list||!state->definition)return;
    SendMessageW(state->list,LB_RESETCONTENT,0,0);
    const CsSim& sim=*state->definition;
    for(int i=0;i<sim.gate_count;i++){
        const CsGate& gate=sim.gates[i];const wchar_t* names[]={L"Input",L"Output",L"AND",L"OR",L"XOR",L"NOT",L"NAND",L"NOR",L"Clock",L"Custom"};
        wchar_t line[160];int type=std::clamp((int)gate.type,0,9);
        std::swprintf(line,160,L"%d  %ls  (%d, %d)",i,names[type],gate.x,gate.y);
        SendMessageW(state->list,LB_ADDSTRING,0,(LPARAM)line);
    }
}
void chip_editor_status(ChipEditorState* state,const wchar_t* message){if(state&&state->status)SetWindowTextW(state->status,message);}
LRESULT CALLBACK chip_editor_proc(HWND window,UINT message,WPARAM wp,LPARAM lp){
    ChipEditorState* state=(ChipEditorState*)GetWindowLongPtrW(window,GWLP_USERDATA);
    if(message==WM_NCCREATE){auto* create=(CREATESTRUCTW*)lp;state=(ChipEditorState*)create->lpCreateParams;SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)state);}
    switch(message){
    case WM_CREATE:{
        state=(ChipEditorState*)GetWindowLongPtrW(window,GWLP_USERDATA);
        state->list=CreateWindowExW(WS_EX_CLIENTEDGE,L"LISTBOX",L"",WS_CHILD|WS_VISIBLE|WS_VSCROLL|LBS_EXTENDEDSEL|LBS_NOTIFY,10,10,340,300,window,(HMENU)CHIP_LIST,GetModuleHandleW(nullptr),nullptr);
        CreateWindowW(L"STATIC",L"Add internal component",WS_CHILD|WS_VISIBLE,365,12,220,22,window,nullptr,GetModuleHandleW(nullptr),nullptr);
        state->type=CreateWindowW(L"COMBOBOX",L"",WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,365,38,220,180,window,(HMENU)CHIP_TYPE,GetModuleHandleW(nullptr),nullptr);
        const wchar_t* types[]={L"AND",L"OR",L"XOR",L"NOT",L"NAND",L"NOR",L"Clock"};
        const int values[]={CS_AND,CS_OR,CS_XOR,CS_NOT,CS_NAND,CS_NOR,CS_CLOCK};
        for(int i=0;i<7;i++){int item=(int)SendMessageW(state->type,CB_ADDSTRING,0,(LPARAM)types[i]);SendMessageW(state->type,CB_SETITEMDATA,item,values[i]);}
        SendMessageW(state->type,CB_SETCURSEL,0,0);
        CreateWindowW(L"STATIC",L"Destination pin",WS_CHILD|WS_VISIBLE,365,76,220,20,window,nullptr,GetModuleHandleW(nullptr),nullptr);
        state->pin=CreateWindowW(L"COMBOBOX",L"",WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,365,98,220,120,window,(HMENU)CHIP_PIN,GetModuleHandleW(nullptr),nullptr);
        SendMessageW(state->pin,CB_ADDSTRING,0,(LPARAM)L"Input A");SendMessageW(state->pin,CB_ADDSTRING,0,(LPARAM)L"Input B");SendMessageW(state->pin,CB_SETCURSEL,0,0);
        CreateWindowW(L"BUTTON",L"Add component",WS_CHILD|WS_VISIBLE|WS_TABSTOP,365,140,220,30,window,(HMENU)CHIP_ADD,GetModuleHandleW(nullptr),nullptr);
        CreateWindowW(L"BUTTON",L"Connect selected gates",WS_CHILD|WS_VISIBLE|WS_TABSTOP,365,176,220,30,window,(HMENU)CHIP_CONNECT,GetModuleHandleW(nullptr),nullptr);
        CreateWindowW(L"BUTTON",L"Nest selected circuit",WS_CHILD|WS_VISIBLE|WS_TABSTOP,365,212,220,30,window,(HMENU)CHIP_NEST,GetModuleHandleW(nullptr),nullptr);
        state->status=CreateWindowW(L"STATIC",L"Input/output pin counts are fixed for this instance.",WS_CHILD|WS_VISIBLE,10,320,575,36,window,(HMENU)CHIP_STATUS,GetModuleHandleW(nullptr),nullptr);
        CreateWindowW(L"BUTTON",L"Save definition",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,365,270,105,32,window,(HMENU)CHIP_SAVE,GetModuleHandleW(nullptr),nullptr);
        CreateWindowW(L"BUTTON",L"Cancel",WS_CHILD|WS_VISIBLE|WS_TABSTOP,480,270,105,32,window,(HMENU)CHIP_CANCEL,GetModuleHandleW(nullptr),nullptr);
        chip_editor_refresh(state);return 0;
    }
    case WM_SIZE:{
        if(!state)return 0;int w=LOWORD(lp),h=HIWORD(lp);
        MoveWindow(state->list,10,10,std::max(180,w-260),std::max(120,h-92),TRUE);
        int x=std::max(200,w-240);MoveWindow(state->type,x,38,220,180,TRUE);MoveWindow(state->pin,x,98,220,120,TRUE);
        MoveWindow(GetDlgItem(window,CHIP_ADD),x,140,220,30,TRUE);MoveWindow(GetDlgItem(window,CHIP_CONNECT),x,176,220,30,TRUE);MoveWindow(GetDlgItem(window,CHIP_NEST),x,212,220,30,TRUE);
        MoveWindow(state->status,10,h-72,std::max(180,w-260),50,TRUE);MoveWindow(GetDlgItem(window,CHIP_SAVE),x,h-58,105,32,TRUE);MoveWindow(GetDlgItem(window,CHIP_CANCEL),x+115,h-58,105,32,TRUE);return 0;
    }
    case WM_COMMAND:
        if(!state||!state->definition)return 0;
        switch(LOWORD(wp)){
        case CHIP_ADD:{
            int selected=(int)SendMessageW(state->type,CB_GETCURSEL,0,0);int type=(int)SendMessageW(state->type,CB_GETITEMDATA,selected,0);
            const char* names[]={"AND","OR","XOR","NOT","NAND","NOR","Clock"};int id=cs_add_gate(state->definition.get(),(CsGateType)type,80+(state->definition->gate_count%4)*72,80+(state->definition->gate_count/4)*48,names[selected]);
            if(id>=0){chip_editor_refresh(state);chip_editor_status(state,L"Component added. Select two gates and connect source to destination.");}else chip_editor_status(state,L"Could not add component: definition capacity reached.");return 0;
        }
        case CHIP_CONNECT:{
            int ids[2];int count=(int)SendMessageW(state->list,LB_GETSELCOUNT,0,0);
            if(count!=2||SendMessageW(state->list,LB_GETSELITEMS,2,(LPARAM)ids)!=2){chip_editor_status(state,L"Select exactly two gates: source first, destination second.");return 0;}
            int pin=(int)SendMessageW(state->pin,CB_GETCURSEL,0,0);
            if(cs_connect(state->definition.get(),ids[0],ids[1],pin)){chip_editor_status(state,L"Connection added.");}else chip_editor_status(state,L"Connection rejected. Check gate types, pin and dependency direction.");return 0;
        }
        case CHIP_NEST:{
            int count=(int)SendMessageW(state->list,LB_GETSELCOUNT,0,0);if(count<2||count>CS_MAX_GATES){chip_editor_status(state,L"Select at least two gates to create a nested chip.");return 0;}
            std::vector<int> ids((size_t)count);SendMessageW(state->list,LB_GETSELITEMS,count,(LPARAM)ids.data());int outputs[CS_MAX_GATES];
            int made=cs_create_custom_chip_from_selection(state->definition.get(),ids.data(),count,260,160,"Nested",outputs,CS_MAX_GATES);
            if(made>0){chip_editor_refresh(state);chip_editor_status(state,L"Nested custom-chip instance created inside this definition.");}else chip_editor_status(state,L"Selection cannot be converted into a nested combinational chip.");return 0;
        }
        case CHIP_SAVE:{
            history_record(state->owner);bool ok=false;
            {std::lock_guard<std::mutex> lock(state->owner->sim_mutex);ok=cs_update_custom_chip_instance(&state->owner->sim,state->instance,state->definition.get())!=0;if(ok)cs_render_snapshot_capture(&state->owner->sim,&state->owner->snapshot);}
            if(ok){state->saved=true;DestroyWindow(window);}else chip_editor_status(state,L"Could not save. Keep the original input/output pin counts and use a valid combinational definition.");return 0;
        }
        case CHIP_CANCEL:DestroyWindow(window);return 0;
        }
        break;
    case WM_CLOSE:DestroyWindow(window);return 0;
    }
    return DefWindowProcW(window,message,wp,lp);
}
bool show_chip_editor(HWND owner,int gate){
    if(!app||gate<0||gate>=app->snapshot.gate_count)return false;
    app->running=false;int iid=-1;auto definition=std::make_unique<CsSim>();int inputs[CS_MAX_GATES],outputs[CS_MAX_GATES],count=0;
    {std::lock_guard<std::mutex> lock(app->sim_mutex);iid=cs_gate_instance(&app->sim,gate);if(iid>=0)count=cs_copy_custom_chip_definition(&app->sim,iid,definition.get(),inputs,CS_MAX_GATES,outputs,CS_MAX_GATES);}
    if(iid<0||count<=0){set_status(app,L"Selected component is not an editable custom-chip instance.");return false;}
    static bool registered=false;if(!registered){WNDCLASSW cls{};cls.lpfnWndProc=chip_editor_proc;cls.hInstance=GetModuleHandleW(nullptr);cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);cls.lpszClassName=L"CPUSimChipEditor";if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;registered=true;}
    ChipEditorState state{};state.owner=app;state.instance=iid;state.definition=std::move(definition);
    RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);int width=640,height=420;
    EnableWindow(owner,FALSE);
    HWND dialog=CreateWindowExW(WS_EX_DLGMODALFRAME,L"CPUSimChipEditor",L"Custom Chip Definition Editor",WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_VISIBLE|WS_CLIPCHILDREN,
        work.left+(work.right-work.left-width)/2,work.top+(work.bottom-work.top-height)/2,width,height,owner,nullptr,GetModuleHandleW(nullptr),&state);
    if(!dialog){EnableWindow(owner,TRUE);return false;}
    MSG message{};while(IsWindow(dialog)&&GetMessageW(&message,nullptr,0,0)>0){if(!IsDialogMessageW(dialog,&message)){TranslateMessage(&message);DispatchMessageW(&message);}}
    EnableWindow(owner,TRUE);SetForegroundWindow(owner);
    set_status(app,state.saved?L"Custom-chip definition saved. Other instances retain their previous shared definition.":L"Custom-chip editing cancelled.");
    InvalidateRect(owner,nullptr,FALSE);return state.saved;
}
LRESULT CALLBACK wndproc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{ SetTimer(hwnd,TIMER_FRAME,33,nullptr); SetTimer(hwnd,TIMER_METRICS,500,nullptr); app->android_rotate_button=CreateWindowW(L"BUTTON",L"Rotate device",WS_CHILD|WS_TABSTOP|BS_PUSHBUTTON,0,0,112,26,hwnd,(HMENU)ID_ANDROID_ROTATE,GetModuleHandleW(nullptr),nullptr); ShowWindow(app->android_rotate_button,SW_HIDE); app->android_fold_button=CreateWindowW(L"BUTTON",L"Unfold",WS_CHILD|WS_TABSTOP|BS_PUSHBUTTON,0,0,88,26,hwnd,(HMENU)ID_ANDROID_FOLD,GetModuleHandleW(nullptr),nullptr); ShowWindow(app->android_fold_button,SW_HIDE); GESTURECONFIG gestures[2]{};gestures[0].dwID=GID_TWOFINGERTAP;gestures[0].dwWant=GC_TWOFINGERTAP;gestures[1].dwID=GID_PAN;gestures[1].dwWant=GC_PAN;SetGestureConfig(hwnd,0,2,gestures,sizeof(GESTURECONFIG));return 0; }
    case WM_PAINT:{PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);RECT r{};GetClientRect(hwnd,&r);HDC back=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,std::max<LONG>(1,r.right),std::max<LONG>(1,r.bottom));HGDIOBJ prior=SelectObject(back,bitmap);render(hwnd,back);BitBlt(dc,0,0,r.right,r.bottom,back,0,0,SRCCOPY);SelectObject(back,prior);DeleteObject(bitmap);DeleteDC(back);EndPaint(hwnd,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_TIMER: drain_native_input(app); if(wp==TIMER_METRICS){auto now=std::chrono::steady_clock::now();auto ticks=app->ticks.load();unsigned long long delta=ticks>=app->metric_last_ticks?ticks-app->metric_last_ticks:ticks;double elapsed=std::chrono::duration<double>(now-app->metric_last_time).count();if(elapsed>0)app->current_tps=delta/elapsed;app->metric_accumulated_ticks+=delta;double total=std::chrono::duration<double>(now-app->metric_start_time).count();app->average_tps=total>0?app->metric_accumulated_ticks/total:0;app->metric_last_ticks=ticks;app->metric_last_time=now;InvalidateRect(hwnd,nullptr,FALSE);return 0;} if(wp==TIMER_LONG_PRESS){ KillTimer(hwnd,TIMER_LONG_PRESS); auto& t=app->touch[0]; if(t.active&&!t.moved&&!app->long_press_fired&&GetTickCount()-t.started>=600){ app->long_press_fired=true;app->suppress_touch_click=true;show_context_menu(hwnd,t.start); } return 0; } InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_APP+1:InvalidateRect(hwnd,nullptr,FALSE);return 0;
    case WM_APP+2:{std::unique_ptr<std::wstring> value((std::wstring*)lp);if(value)set_status(app,*value);return 0;}
    case WM_LBUTTONDOWN:{
        native_pointer_event(app,CS_INPUT_POINTER_DOWN,CS_DEVICE_MOUSE,0,GET_X_LPARAM(lp),GET_Y_LPARAM(lp),CS_BUTTON_PRIMARY);
        if(app->suppress_touch_click){app->suppress_touch_click=false;return 0;}
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);app->mouse_down={x,y};app->mouse_pan_active=false;app->mouse_pan_moved=false;app->mouse_gate_drag_active=false;
        RECT client{};GetClientRect(hwnd,&client);
        if(y>=TOOLBAR_H&&y<client.bottom-STATUS_H){
            CsRenderSnapshot snap{};{std::lock_guard<std::mutex> l(app->sim_mutex);snap=app->snapshot;}
            int input_gate=-1,input_index=-1;
            if(find_input_pin(app,snap,x,y,input_gate,input_index)){
                app->highlighted_input_gate=input_gate;app->highlighted_input_index=input_index;
                RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE);
                int connected=-1,connection_count=0;
                for(int wi=0;wi<snap.wire_count;wi++)if(snap.wires[wi].to==input_gate&&snap.wires[wi].input==input_index){connected=wi;connection_count++;}
                if(connection_count>1){
                    app->highlighted_input_gate=input_gate;app->highlighted_input_index=input_index;
                    set_status(app,L"Cannot drag this input: multiple output wires are connected. All incoming wires are highlighted.");
                    RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE);
                    MessageBoxW(hwnd,L"This input has multiple output connections. Dragging it would be ambiguous. All wires connected to this input have been highlighted.",L"Multiple connections",MB_OK|MB_ICONWARNING);
                    return 0;
                }
                if(connection_count==1){
                    history_record(app);app->input_rewire_active=true;app->input_rewire_original=snap.wires[connected];app->input_rewire_target=-1;app->input_rewire_target_input=-1;app->input_rewire_cursor={x,y};
                    SetCapture(hwnd);set_status(app,L"Drag the blue input pin to another blue input pin to move the wire destination. Release elsewhere to remove it.");RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE);return 0;
                }
                RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE);
                return 0;
            }
            int output_source=-1;
            if(find_output_pin(app,snap,x,y,output_source)){
                app->connection_drag_active=true;app->connection_drag_source=output_source;app->connection_drag_target=-1;app->connection_drag_input=-1;app->connection_drag_cursor={x,y};SetCapture(hwnd);set_status(app,L"Drag the output pin to a gate input pin to create a connection.");InvalidateRect(hwnd,nullptr,FALSE);return 0;
            }
            int endpoint_wire=-1,endpoint_side=-1;double endpoint_best=324.0;
            for(int i=0;i<snap.wire_count;i++){
                if(i!=app->selected_wire)continue;
                CsWireRoute route{};if(!cs_wire_route(&snap,i,&route)||route.count<2)continue;
                POINT source{canvas_x(app,route.points[0].x),canvas_y(app,route.points[0].y)};
                POINT destination{canvas_x(app,route.points[route.count-1].x),canvas_y(app,route.points[route.count-1].y)};
                double ds=(x-source.x)*(x-source.x)+(y-source.y)*(y-source.y);
                double dt=(x-destination.x)*(x-destination.x)+(y-destination.y)*(y-destination.y);
                if(ds<endpoint_best){endpoint_best=ds;endpoint_wire=i;endpoint_side=0;}
                if(dt<endpoint_best){endpoint_best=dt;endpoint_wire=i;endpoint_side=1;}
            }
            if(endpoint_wire>=0&&endpoint_best<=324.0){history_record(app);app->wire_drag_active=true;app->wire_drag_endpoint=endpoint_side;app->wire_drag_original=snap.wires[endpoint_wire];app->wire_drag_target=-1;app->selected_wire=endpoint_wire;SetCapture(hwnd);set_status(app,L"Dragging wire endpoint. Release on a component to reconnect.");InvalidateRect(hwnd,nullptr,FALSE);return 0;}
            int hit=-1;for(int i=0;i<snap.gate_count;i++){int gx=canvas_x(app,snap.gates[i].x),gy=canvas_y(app,snap.gates[i].y);if(abs(x-gx)<=gate_hit_radius_x(app)&&abs(y-gy)<=gate_hit_radius_y(app)){hit=i;break;}}
            if(hit>=0){history_record(app);app->selected_wire=-1;app->gate_drag_anchor={x,y};for(int gi=0;gi<snap.gate_count;gi++){app->gate_drag_start_x[gi]=snap.gates[gi].x;app->gate_drag_start_y[gi]=snap.gates[gi].y;}bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;if(!ctrl){std::fill(std::begin(app->selected_gates),std::end(app->selected_gates),false);int group=snap.gates[hit].group;if(group>=0){for(int gi=0;gi<snap.gate_count;gi++)if(snap.gates[gi].group==group)app->selected_gates[gi]=true;}else app->selected_gates[hit]=true;app->selected_gate=hit;}else{app->selected_gates[hit]=!app->selected_gates[hit];app->selected_gate=app->selected_gates[hit]?hit:-1;}app->mouse_gate_drag_active=app->selected_gates[hit];SetCapture(hwnd);set_status(app,ctrl?L"Selection toggled. Ctrl-click adds or removes components.":L"Component selected. Drag to move.");InvalidateRect(hwnd,nullptr,FALSE);}
            else {int wire_hit=-1;double best=324.0;for(int i=0;i<snap.wire_count;i++){double dist=wire_distance_squared(app,snap,snap.wires[i],x,y);if(dist<best){best=dist;wire_hit=i;}}if(wire_hit>=0){app->selected_wire=wire_hit;app->selected_gate=-1;app->highlighted_input_gate=-1;app->highlighted_input_index=-1;std::fill(std::begin(app->selected_gates),std::end(app->selected_gates),false);set_status(app,L"Wire selected. Press Delete to disconnect it.");InvalidateRect(hwnd,nullptr,FALSE);}else{app->selected_wire=-1;app->highlighted_input_gate=-1;app->highlighted_input_index=-1;app->mouse_pan_active=true;SetCapture(hwnd);}}
        }
        return 0;
    }
    case WM_MOUSEMOVE:{
        native_pointer_event(app,CS_INPUT_POINTER_MOVE,CS_DEVICE_MOUSE,0,GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        app->last_canvas_pointer={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        app->last_canvas_pointer_valid=true;
        if(app->input_rewire_active&&(wp&MK_LBUTTON)){
            int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);app->input_rewire_cursor={x,y};
            CsRenderSnapshot snap{};{std::lock_guard<std::mutex> l(app->sim_mutex);snap=app->snapshot;}
            int target=-1,input=-1;if(find_input_pin(app,snap,x,y,target,input)){app->input_rewire_target=target;app->input_rewire_target_input=input;}else{app->input_rewire_target=-1;app->input_rewire_target_input=-1;}
            InvalidateRect(hwnd,nullptr,FALSE);return 0;
        }
        if(app->connection_drag_active&&(wp&MK_LBUTTON)){
            int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);app->connection_drag_cursor={x,y};CsRenderSnapshot snap{};{std::lock_guard<std::mutex> l(app->sim_mutex);snap=app->snapshot;}
            int target=-1,input=-1;if(find_input_pin(app,snap,x,y,target,input)&&target!=app->connection_drag_source){app->connection_drag_target=target;app->connection_drag_input=input;}else{app->connection_drag_target=-1;app->connection_drag_input=-1;}
            InvalidateRect(hwnd,nullptr,FALSE);return 0;
        }
        if(app->wire_drag_active&&(wp&MK_LBUTTON)){int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);CsRenderSnapshot snap{};{std::lock_guard<std::mutex> l(app->sim_mutex);snap=app->snapshot;}app->wire_drag_target=-1;for(int i=0;i<snap.gate_count;i++){int gx=canvas_x(app,snap.gates[i].x),gy=canvas_y(app,snap.gates[i].y);if(abs(x-gx)<=gate_hit_radius_x(app)&&abs(y-gy)<=gate_hit_radius_y(app)){app->wire_drag_target=i;break;}}InvalidateRect(hwnd,nullptr,FALSE);return 0;}
        if((app->mouse_pan_active||app->mouse_gate_drag_active)&&(wp&MK_LBUTTON)){
            int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp),dx=x-app->mouse_down.x,dy=y-app->mouse_down.y;
            if(dx||dy){
                app->mouse_pan_moved=true;
                if(app->mouse_gate_drag_active&&app->selected_gate>=0){
                    /* Absolute anchor-based movement avoids cumulative rounding drift. */
                    int gx=(int)std::lround((x-app->gate_drag_anchor.x)/(2.0*app->zoom));
                    int gy=(int)std::lround((y-app->gate_drag_anchor.y)/(2.0*app->zoom));
                    std::lock_guard<std::mutex> l(app->sim_mutex);
                    int move_ids[CS_MAX_GATES],move_x[CS_MAX_GATES],move_y[CS_MAX_GATES],move_count=0;
                    for(int i=0;i<app->snapshot.gate_count;i++)if(app->selected_gates[i]||i==app->selected_gate){
                        move_ids[move_count]=i;move_x[move_count]=app->gate_drag_start_x[i]+gx;move_y[move_count]=app->gate_drag_start_y[i]+gy;move_count++;
                    }
                    /* Move a selection as one layout transaction so selected
                       nodes can move through one another's old positions, but
                       the final arrangement can never overlap. */
                    cs_move_gates(&app->sim,move_ids,move_x,move_y,move_count);
                    cs_render_snapshot_capture(&app->sim,&app->snapshot);
                }else{
                    app->view_x=std::clamp(app->view_x-dx,-4096,8192);app->view_y=std::clamp(app->view_y-dy,-4096,8192);
                    SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_POS;si.nPos=app->view_x;SetScrollInfo(hwnd,SB_HORZ,&si,TRUE);si.nPos=app->view_y;SetScrollInfo(hwnd,SB_VERT,&si,TRUE);
                    app->mouse_down={x,y};
                }
                InvalidateRect(hwnd,nullptr,FALSE);
            }
            return 0;
        }
        break;
    }
    case WM_LBUTTONUP:{
        native_pointer_event(app,CS_INPUT_POINTER_UP,CS_DEVICE_MOUSE,0,GET_X_LPARAM(lp),GET_Y_LPARAM(lp),CS_BUTTON_PRIMARY);
        if(app->input_rewire_active){
            CsWire original=app->input_rewire_original;int target=app->input_rewire_target,target_input=app->input_rewire_target_input;bool changed=false;
            {
                std::lock_guard<std::mutex> l(app->sim_mutex);
                if(target<0)changed=cs_disconnect(&app->sim,original.to,original.input)!=0;
                else if(target!=original.to||target_input!=original.input){
                    if(cs_disconnect(&app->sim,original.to,original.input)){
                        changed=cs_connect(&app->sim,original.from,target,target_input)!=0;
                        if(!changed)cs_connect(&app->sim,original.from,original.to,original.input);
                    }
                }
                cs_render_snapshot_capture(&app->sim,&app->snapshot);
            }
            app->input_rewire_active=false;app->input_rewire_target=-1;app->input_rewire_target_input=-1;ReleaseCapture();publish(app);
            set_status(app,changed?(target<0?L"Wire removed.":L"Wire destination moved to another input."):L"Wire destination unchanged.");
            InvalidateRect(hwnd,nullptr,FALSE);return 0;
        }
        if(app->connection_drag_active){
            int source=app->connection_drag_source,target=app->connection_drag_target,input=app->connection_drag_input;bool ok=false;
            if(source>=0&&target>=0&&input>=0){history_record(app);std::lock_guard<std::mutex> l(app->sim_mutex);ok=cs_connect(&app->sim,source,target,input)!=0;cs_render_snapshot_capture(&app->sim,&app->snapshot);}
            app->connection_drag_active=false;app->connection_drag_source=-1;app->connection_drag_target=-1;app->connection_drag_input=-1;ReleaseCapture();publish(app);set_status(app,ok?L"Node connection created.":L"Connection cancelled. Drop an output pin onto a highlighted input pin.");InvalidateRect(hwnd,nullptr,FALSE);return 0;
        }
        if(app->wire_drag_active){int target=app->wire_drag_target;bool ok=false;if(target>=0){std::lock_guard<std::mutex> l(app->sim_mutex);const CsWire w=app->wire_drag_original;ok=app->wire_drag_endpoint==0?cs_connect(&app->sim,target,w.to,w.input)!=0:cs_connect(&app->sim,w.from,target,w.input)!=0;cs_render_snapshot_capture(&app->sim,&app->snapshot);}app->wire_drag_active=false;app->wire_drag_endpoint=-1;app->wire_drag_target=-1;ReleaseCapture();publish(app);set_status(app,ok?L"Wire endpoint reconnected.":L"Wire endpoint drag cancelled; drop on a valid component.");InvalidateRect(hwnd,nullptr,FALSE);return 0;}
        if(app->mouse_pan_active||app->mouse_gate_drag_active){app->mouse_pan_active=false;app->mouse_gate_drag_active=false;ReleaseCapture();if(app->mouse_pan_moved)return 0;}
        if(app->suppress_touch_click){app->suppress_touch_click=false;return 0;}
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);RECT client{};GetClientRect(hwnd,&client);
        if(y<client.bottom-STATUS_H){
            CsRenderSnapshot snap{};{std::lock_guard<std::mutex> l(app->sim_mutex);snap=app->snapshot;}
            for(int i=0;i<snap.gate_count;i++)if(snap.gates[i].type==CS_INPUT){
                int gx=canvas_x(app,snap.gates[i].x),gy=canvas_y(app,snap.gates[i].y);
                if(abs(x-gx)<=gate_hit_radius_x(app)&&abs(y-gy)<=gate_hit_radius_y(app)){
                    queue_input_activation(app,i);
                    set_status(app,snap.gates[i].input_mode==CS_INPUT_PULSE?L"Pulse queued; simulation continues.":L"Toggle queued; simulation continues.");break;
                }
            }
        }
        InvalidateRect(hwnd,nullptr,FALSE);return 0;
    }
    case WM_KEYDOWN:{CsInputEvent input_event{};input_event.type=CS_INPUT_KEY_DOWN;input_event.device=CS_DEVICE_KEYBOARD;input_event.code=(uint32_t)wp;input_event.timestamp=input_timestamp();submit_native_input(app,input_event);bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;if(ctrl&&wp=='Z'){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_UNDO,0),0);return 0;}if(ctrl&&wp=='Y'){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_REDO,0),0);return 0;}if(ctrl&&wp=='O'){choose_file(hwnd,false);return 0;}if(ctrl&&wp=='S'){choose_file(hwnd,true);return 0;}if(ctrl&&wp=='N'){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_NEW,0),0);return 0;}if(ctrl&&wp=='A'){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_SELECT_ALL,0),0);return 0;}if(ctrl&&wp=='C'){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_COPY,0),0);return 0;}if(ctrl&&wp=='X'){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_CUT,0),0);return 0;}if(ctrl&&wp=='V'){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_PASTE,0),0);return 0;}if(ctrl&&wp=='D'){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_DUPLICATE,0),0);return 0;}if(wp=='+'||wp==VK_ADD){zoom_to_selection_or_center(hwnd,1.2);return 0;}if(wp=='-'||wp==VK_SUBTRACT){zoom_to_selection_or_center(hwnd,1.0/1.2);return 0;}if(wp=='0'){fit_view(hwnd);return 0;}if(wp==VK_DELETE){SendMessageW(hwnd,WM_COMMAND,MAKEWPARAM(ID_DELETE,0),0);return 0;}if(wp==VK_ESCAPE){app->selected_gate=-1;app->selected_wire=-1;std::fill(std::begin(app->selected_gates),std::end(app->selected_gates),false);app->connection_source=-1;set_status(app,L"Selection cleared.");InvalidateRect(hwnd,nullptr,FALSE);return 0;}if(wp==VK_SPACE&&!(lp&(1L<<30))){app->running=!app->running;set_status(app,app->running?L"Running (Space pauses).":L"Paused (Space runs).");InvalidateRect(hwnd,nullptr,FALSE);return 0;}break;}
    case WM_KEYUP:{CsInputEvent e{};e.type=CS_INPUT_KEY_UP;e.device=CS_DEVICE_KEYBOARD;e.code=(uint32_t)wp;e.timestamp=input_timestamp();submit_native_input(app,e);return 0;}
    case WM_SETFOCUS:{CsInputEvent e{};e.type=CS_INPUT_FOCUS;e.device=CS_DEVICE_SYSTEM;e.value=1;e.timestamp=input_timestamp();submit_native_input(app,e);return 0;}
    case WM_KILLFOCUS:{CsInputEvent e{};e.type=CS_INPUT_FOCUS;e.device=CS_DEVICE_SYSTEM;e.value=0;e.timestamp=input_timestamp();submit_native_input(app,e);return 0;}
    case WM_COMMAND:switch(LOWORD(wp)){
      case ID_ANDROID_ROTATE:if(app->preset==2||app->preset==3||app->preset==4||app->preset==5){app->android_rotated=!app->android_rotated;preset(hwnd,app->preset);}return 0;
      case ID_ANDROID_FOLD:if(app->preset==5){app->android_unfolded=!app->android_unfolded;SetWindowTextW(app->android_fold_button,app->android_unfolded?L"Fold":L"Unfold");preset(hwnd,5);}return 0;
      case ID_GROUP:{int ids[CS_MAX_GATES],count=0;for(int i=0;i<app->snapshot.gate_count;i++)if(app->selected_gates[i]||i==app->selected_gate)ids[count++]=i;if(!count){set_status(app,L"Select one or more components before grouping.");return 0;}history_record(app);bool ok=false;{std::lock_guard<std::mutex> lock(app->sim_mutex);ok=cs_create_group(&app->sim,ids,count,"Commentary")>=0;if(ok)cs_render_snapshot_capture(&app->sim,&app->snapshot);}set_status(app,ok?L"Commentary box created. Grouped components move together; logic is unchanged.":L"Could not create group. Select components from the same existing group.");InvalidateRect(hwnd,nullptr,FALSE);return 0;}case ID_UNGROUP:{int gate=app->selected_gate;if(gate<0){set_status(app,L"Select a grouped component first.");return 0;}history_record(app);bool ok=false;{std::lock_guard<std::mutex> lock(app->sim_mutex);int group=cs_gate_group(&app->sim,gate);ok=cs_ungroup(&app->sim,group)!=0;cs_render_snapshot_capture(&app->sim,&app->snapshot);}set_status(app,ok?L"Commentary box removed.":L"Selected component is not grouped.");InvalidateRect(hwnd,nullptr,FALSE);return 0;}case ID_FEATURE_GALLERY:show_feature_gallery(hwnd);return 0;case ID_COPY:{bool ok=clipboard_copy(app,false);set_status(app,ok?L"Components copied.":L"Select components before copying.");return 0;}case ID_CUT:{bool ok=clipboard_copy(app,true);set_status(app,ok?L"Components cut.":L"Select components before cutting.");InvalidateRect(hwnd,nullptr,FALSE);return 0;}case ID_PASTE:clipboard_paste(app,false);InvalidateRect(hwnd,nullptr,FALSE);return 0;case ID_DUPLICATE:if(clipboard_copy(app,false))clipboard_paste(app,true);else set_status(app,L"Select components before duplicating.");InvalidateRect(hwnd,nullptr,FALSE);return 0;case ID_UNDO:case ID_REDO:{bool undo=LOWORD(wp)==ID_UNDO;bool ok=history_restore(app,undo);publish(app);set_status(app,ok?(undo?L"Undo applied.":L"Redo applied."):(undo?L"Nothing to undo.":L"Nothing to redo."));InvalidateRect(hwnd,nullptr,FALSE);return 0;}case ID_SELECT_ALL:{CsRenderSnapshot snap{};{std::lock_guard<std::mutex> l(app->sim_mutex);snap=app->snapshot;}std::fill(app->selected_gates,app->selected_gates+CS_MAX_GATES,false);for(int i=0;i<snap.gate_count;i++)app->selected_gates[i]=true;app->selected_gate=snap.gate_count?0:-1;set_status(app,L"All components selected.");InvalidateRect(hwnd,nullptr,FALSE);return 0;}case ID_NEW:app->running=false;history_record(app);{std::lock_guard<std::mutex> l(app->sim_mutex);cs_init(&app->sim);cs_render_snapshot_capture(&app->sim,&app->snapshot);}app->selected_gate=-1;std::fill(std::begin(app->selected_gates),std::end(app->selected_gates),false);app->connection_source=-1;app->view_x=app->view_y=0;set_status(app,L"New blank project created.");InvalidateRect(hwnd,nullptr,FALSE);return 0;case ID_DELETE:{int removed=0;history_record(app);{std::lock_guard<std::mutex> l(app->sim_mutex);if(app->selected_wire>=0&&app->selected_wire<app->sim.wire_count){CsWire wire=app->sim.wires[app->selected_wire];removed=cs_disconnect(&app->sim,wire.to,wire.input);}else for(int i=app->snapshot.gate_count-1;i>=0;i--)if(app->selected_gates[i]||i==app->selected_gate)removed+=cs_remove_gate(&app->sim,i)!=0;cs_render_snapshot_capture(&app->sim,&app->snapshot);}app->selected_wire=-1;app->selected_gate=-1;std::fill(std::begin(app->selected_gates),std::end(app->selected_gates),false);app->connection_source=-1;set_status(app,removed?L"Deleted/disconnected "+std::to_wstring(removed)+L" selected item(s).":L"No components or wires selected.");InvalidateRect(hwnd,nullptr,FALSE);return 0;}case ID_REVERSE:app->running=false;{std::lock_guard<std::mutex> l(app->sim_mutex);bool ok=cs_reverse(&app->sim)!=0;cs_render_snapshot_capture(&app->sim,&app->snapshot);set_status(app,ok?L"Reversed one simulation step.":L"No earlier simulation state is available.");}InvalidateRect(hwnd,nullptr,FALSE);return 0;case ID_DEMO:load_demo(hwnd);return 0;case ID_OPEN:choose_file(hwnd,false);return 0;case ID_SAVE:choose_file(hwnd,true);return 0;
      case ID_STEP:app->running=false;{std::lock_guard<std::mutex> l(app->sim_mutex);cs_step(&app->sim);}publish(app);InvalidateRect(hwnd,nullptr,FALSE);return 0;
      case ID_RUN:app->running=!app->running;InvalidateRect(hwnd,nullptr,FALSE);return 0;
      case ID_RENAME:if(app->context_gate>=0)show_rename_dialog(hwnd,app->context_gate);return 0;
      case ID_INPUT_MODE:if(app->context_input>=0){history_record(app);std::lock_guard<std::mutex> l(app->sim_mutex);int mode=cs_input_mode(&app->sim,app->context_input);cs_set_input_mode(&app->sim,app->context_input,mode==CS_INPUT_PULSE?CS_INPUT_TOGGLE:CS_INPUT_PULSE);cs_render_snapshot_capture(&app->sim,&app->snapshot);set_status(app,mode==CS_INPUT_PULSE?L"Input mode: Toggle":L"Input mode: Pulse");}return 0;
      case ID_BREAKPOINT:if(app->context_gate>=0){std::lock_guard<std::mutex> l(app->sim_mutex);int on=!app->snapshot.breakpoints[app->context_gate];cs_set_breakpoint(&app->sim,app->context_gate,on);cs_render_snapshot_capture(&app->sim,&app->snapshot);set_status(app,on?L"Breakpoint enabled.":L"Breakpoint removed.");InvalidateRect(hwnd,nullptr,FALSE);}return 0;
      case ID_WATCHPOINT:if(app->context_gate>=0){std::lock_guard<std::mutex> l(app->sim_mutex);int on=!app->snapshot.watchpoints[app->context_gate];cs_set_watchpoint(&app->sim,app->context_gate,on,app->snapshot.gates[app->context_gate].value);cs_render_snapshot_capture(&app->sim,&app->snapshot);set_status(app,on?L"Watchpoint enabled.":L"Watchpoint removed.");InvalidateRect(hwnd,nullptr,FALSE);}return 0;
      case ID_OPT_MINIMAL:case ID_OPT_ADVANCED:{std::lock_guard<std::mutex> l(app->sim_mutex);cs_set_optimization_level(&app->sim,LOWORD(wp)==ID_OPT_ADVANCED?1:0);cs_render_snapshot_capture(&app->sim,&app->snapshot);set_status(app,LOWORD(wp)==ID_OPT_ADVANCED?L"Optimization: Advanced":L"Optimization: Minimal");InvalidateRect(hwnd,nullptr,FALSE);return 0;}
      case ID_PROFILING:{std::lock_guard<std::mutex> l(app->sim_mutex);int enabled=!app->sim.profile_enabled;cs_set_profiling(&app->sim,enabled);set_status(app,enabled?L"Profiling enabled.":L"Profiling disabled.");return 0;}case ID_PROFILE_RESET:{std::lock_guard<std::mutex> l(app->sim_mutex);cs_profile_reset(&app->sim);set_status(app,L"Profiling counters reset.");return 0;}case ID_PROFILE_REPORT:{CsProfile p{};char report[2048]{};{std::lock_guard<std::mutex> l(app->sim_mutex);cs_profile_get(&app->sim,&p);}std::snprintf(report,sizeof(report),"Simulation profiling\nTicks: %llu\nGates evaluated: %llu\nLogic operations: %llu\nInstance executions: %llu\nFused operations: %llu\nPlan rebuilds: %llu\nOptimized nodes: %llu\nConstant folds: %llu\nCoalesced nodes: %llu\nDeduplicated links: %llu",(unsigned long long)p.ticks,(unsigned long long)p.gates_evaluated,(unsigned long long)p.logic_operations,(unsigned long long)p.instance_executions,(unsigned long long)p.fused_operations,(unsigned long long)p.plan_rebuilds,(unsigned long long)p.optimized_nodes,(unsigned long long)p.constant_folds,(unsigned long long)p.coalesced_nodes,(unsigned long long)p.links_deduplicated);std::wstring msg(report,report+std::strlen(report));MessageBoxW(hwnd,msg.c_str(),L"CPUSim Profiling",MB_OK|MB_ICONINFORMATION);return 0;}case ID_OPT_REPORT:{char report[8192]{};{std::lock_guard<std::mutex> l(app->sim_mutex);cs_optimizer_report(&app->sim,report,sizeof(report));}std::wstring msg(report,report+std::strlen(report));MessageBoxW(hwnd,msg.c_str(),L"CPUSim Optimization Report",MB_OK|MB_ICONINFORMATION);return 0;}
      case ID_CREATE_CHIP:{
        int ids[CS_MAX_GATES],outputs[CS_MAX_GATES],count=0,minx=INT_MAX,miny=INT_MAX;
        for(int i=0;i<app->snapshot.gate_count;i++)if(app->selected_gates[i]||i==app->selected_gate){ids[count++]=i;minx=std::min(minx,(int)app->snapshot.gates[i].x);miny=std::min(miny,(int)app->snapshot.gates[i].y);}
        if(count<2){set_status(app,L"Select at least two connected components to create a custom chip.");return 0;}
        history_record(app);int made=0;
        {std::lock_guard<std::mutex> lock(app->sim_mutex);made=cs_create_custom_chip_from_selection(&app->sim,ids,count,minx+120,miny,"Custom",outputs,CS_MAX_GATES);if(made>0)cs_render_snapshot_capture(&app->sim,&app->snapshot);}
        if(made>0){std::fill(std::begin(app->selected_gates),std::end(app->selected_gates),false);app->selected_gate=outputs[0];for(int i=0;i<made;i++)app->selected_gates[outputs[i]]=true;app->selected_wire=-1;set_status(app,L"Reusable custom chip created. Its definition is shared by future instances; nested chips are retained.");}
        else set_status(app,L"Could not create custom chip. Selection must be a valid connected combinational circuit.");
        InvalidateRect(hwnd,nullptr,FALSE);return 0;
      }
      case ID_DUPLICATE_CHIP:{
        int gate=app->selected_gate;if(gate<0){for(int i=0;i<app->snapshot.gate_count;i++)if(app->selected_gates[i]){gate=i;break;}}
        if(gate<0){set_status(app,L"Select a custom-chip output to duplicate.");return 0;}
        int outputs[CS_MAX_GATES],made=0;const CsGate& source=app->snapshot.gates[gate];history_record(app);
        {std::lock_guard<std::mutex> lock(app->sim_mutex);int iid=cs_gate_instance(&app->sim,gate);if(iid>=0)made=cs_duplicate_custom_chip_instance(&app->sim,iid,source.x+48,source.y+24,"Custom",outputs,CS_MAX_GATES);if(made>0)cs_render_snapshot_capture(&app->sim,&app->snapshot);}
        if(made>0){std::fill(std::begin(app->selected_gates),std::end(app->selected_gates),false);app->selected_gate=outputs[0];for(int i=0;i<made;i++)app->selected_gates[outputs[i]]=true;set_status(app,L"Custom-chip instance duplicated. The definition remains shared.");}
        else set_status(app,L"Selected component is not a custom-chip instance.");
        InvalidateRect(hwnd,nullptr,FALSE);return 0;
      }
      case ID_EDIT_CHIP:{int gate=app->selected_gate;if(gate<0)for(int i=0;i<app->snapshot.gate_count;i++)if(app->selected_gates[i]){gate=i;break;}show_chip_editor(hwnd,gate);return 0;}
      case ID_ADD_INPUT:case ID_ADD_OUTPUT:case ID_ADD_AND:case ID_ADD_OR:case ID_ADD_XOR:case ID_ADD_NOT:case ID_ADD_NAND:case ID_ADD_NOR:case ID_ADD_CLOCK:{history_record(app);CsGateType types[]={CS_INPUT,CS_OUTPUT,CS_AND,CS_OR,CS_XOR,CS_NOT,CS_NAND,CS_NOR,CS_CLOCK};int type=(int)LOWORD(wp)-(int)ID_ADD_INPUT;if(type<0||type>=9)return 0;char name[CS_NAME]{};const char* names[]={"Input","Output","AND","OR","XOR","NOT","NAND","NOR","Clock"};std::strncpy(name,names[type],CS_NAME-1);RECT client{};GetClientRect(hwnd,&client);int px=app->placement_x,py=app->placement_y;if(!app->placement_from_context){px=(int)std::lround((client.right/2-80+app->view_x)/(2.0*app->zoom));py=(int)std::lround(((client.bottom-STATUS_H+TOOLBAR_H)/2-TOOLBAR_H-45+app->view_y)/(2.0*app->zoom));}bool ok=false;{std::lock_guard<std::mutex> l(app->sim_mutex);ok=cs_add_gate(&app->sim,types[type],px,py,name)>=0;cs_render_snapshot_capture(&app->sim,&app->snapshot);}set_status(app,ok?L"Component added.":L"Could not add component (capacity or placement limit).");InvalidateRect(hwnd,nullptr,FALSE);return 0;}
      case ID_RESET:app->running=false;{std::lock_guard<std::mutex> l(app->sim_mutex);cs_reset(&app->sim);}publish(app);InvalidateRect(hwnd,nullptr,FALSE);return 0;
case ID_ZOOM_OUT:zoom_to_selection_or_center(hwnd,1.0/1.2);return 0;case ID_ZOOM_IN:zoom_to_selection_or_center(hwnd,1.2);return 0;case ID_FIT_VIEW:fit_view(hwnd);return 0;case ID_PRESET_DESKTOP:preset(hwnd,0);return 0;case ID_PRESET_PSP:preset(hwnd,1);return 0;case ID_PRESET_ANDROID:app->android_tablet=false;app->android_square=false;app->android_foldable=true;app->android_foldable_square=false;app->android_unfolded=false;app->android_rotated=false;preset(hwnd,5);return 0;case ID_PRESET_ANDROID_FOLDABLE_SQUARE:app->android_tablet=false;app->android_square=false;app->android_foldable=true;app->android_foldable_square=true;app->android_unfolded=false;app->android_rotated=false;preset(hwnd,5);return 0;case ID_PRESET_ANDROID_TABLET:app->android_tablet=true;app->android_square=false;app->android_foldable=false;app->android_foldable_square=false;app->android_unfolded=false;app->android_rotated=false;preset(hwnd,3);return 0;case ID_PRESET_ANDROID_SQUARE:app->android_tablet=true;app->android_square=true;app->android_foldable=false;app->android_foldable_square=false;app->android_unfolded=false;app->android_rotated=false;preset(hwnd,4);return 0;
case ID_CHECK_UPDATES:check_updates(hwnd);return 0;}
      break;
    case WM_NCHITTEST:{
        LRESULT hit=DefWindowProcW(hwnd,msg,wp,lp);
        const bool android_preview=app->preset==2||app->preset==3||app->preset==4||app->preset==5;
        if(android_preview){
            /* Android device previews resize from corners only. Side-only
               resizing changes one axis independently and can fight the
               aspect-ratio correction during interactive sizing. */
            if(hit==HTLEFT||hit==HTRIGHT||hit==HTTOP||hit==HTBOTTOM)
                return HTCLIENT;
        }
        return hit;
    }
    case WM_SIZING:{
        if(app->preset==2||app->preset==3||app->preset==4||app->preset==5){
            RECT* r=(RECT*)lp;
            RECT client{0,0,0,0};
            DWORD style=(DWORD)GetWindowLongPtrW(hwnd,GWL_STYLE);
            DWORD ex=(DWORD)GetWindowLongPtrW(hwnd,GWL_EXSTYLE);
            AdjustWindowRectEx(&client,style,GetMenu(hwnd)!=nullptr,ex);
            const int frame_w=client.right-client.left;
            const int frame_h=client.bottom-client.top;
            const int base_w=app->android_foldable?(app->android_unfolded?(app->android_foldable_square?640:600):320):(app->android_square?600:(app->android_tablet?480:320));
            const int base_h=app->android_foldable?640:(app->android_square?600:(app->android_tablet?768:640));
            const double ratio=app->android_rotated?(double)base_h/base_w:(double)base_w/base_h;
            int cw=std::max(1,(int)(r->right-r->left)-frame_w);
            int ch=std::max(1,(int)(r->bottom-r->top)-frame_h);
            const bool left=wp==WMSZ_LEFT||wp==WMSZ_TOPLEFT||wp==WMSZ_BOTTOMLEFT;
            const bool right=wp==WMSZ_RIGHT||wp==WMSZ_TOPRIGHT||wp==WMSZ_BOTTOMRIGHT;
            const bool top=wp==WMSZ_TOP||wp==WMSZ_TOPLEFT||wp==WMSZ_TOPRIGHT;
            const bool bottom=wp==WMSZ_BOTTOM||wp==WMSZ_BOTTOMLEFT||wp==WMSZ_BOTTOMRIGHT;
            const bool corner=(left||right)&&(top||bottom);
            /* Corner drags use width as the single authoritative axis.
               A fixed driver prevents the width/height decision from
               oscillating between WM_SIZING messages, which caused visible
               flicker during diagonal resizing. Side-only drags are blocked
               in WM_NCHITTEST above. */
            (void)corner;
            cw=std::max(1,cw);
            ch=std::max(1,(int)std::lround(cw/ratio));
            if(left) r->left=r->right-(cw+frame_w);
            else if(right) r->right=r->left+cw+frame_w;
            if(top) r->top=r->bottom-(ch+frame_h);
            else if(bottom) r->bottom=r->top+ch+frame_h;
            return TRUE;
        }
        break;
    }
    case WM_SIZE:{
        update_window_title(hwnd);RECT r{};GetClientRect(hwnd,&r);if(app->android_rotate_button){if(app->preset==2||app->preset==3||app->preset==4||app->preset==5){MoveWindow(app->android_rotate_button,std::max(8,(int)r.right-124),8,116,28,TRUE);ShowWindow(app->android_rotate_button,SW_SHOW);}else ShowWindow(app->android_rotate_button,SW_HIDE);}if(app->android_fold_button){if(app->preset==5){MoveWindow(app->android_fold_button,std::max(8,(int)r.right-220),8,88,28,TRUE);SetWindowTextW(app->android_fold_button,app->android_unfolded?L"Fold":L"Unfold");ShowWindow(app->android_fold_button,SW_SHOW);}else ShowWindow(app->android_fold_button,SW_HIDE); }SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_RANGE|SIF_PAGE|SIF_POS;si.nMin=-4096;si.nMax=8192;si.nPage=(UINT)std::max<LONG>(1L,r.right);si.nPos=app->view_x;SetScrollInfo(hwnd,SB_HORZ,&si,TRUE);si.nPage=(UINT)std::max<LONG>(1,r.bottom-TOOLBAR_H-STATUS_H);si.nPos=app->view_y;SetScrollInfo(hwnd,SB_VERT,&si,TRUE);InvalidateRect(hwnd,nullptr,FALSE);return 0;
    }
    case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:{int delta=GET_WHEEL_DELTA_WPARAM(wp);{CsInputEvent e{};e.type=CS_INPUT_WHEEL;e.device=CS_DEVICE_MOUSE;e.dx=msg==WM_MOUSEHWHEEL?delta:0;e.dy=msg==WM_MOUSEWHEEL?delta:0;e.timestamp=input_timestamp();submit_native_input(app,e);}if(msg==WM_MOUSEWHEEL&&(GetKeyState(VK_CONTROL)&0x8000)){POINT anchor{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(hwnd,&anchor);zoom_at(hwnd,std::pow(1.15,delta/(double)WHEEL_DELTA),anchor);return 0;}bool horizontal=msg==WM_MOUSEHWHEEL;double& remainder=horizontal?app->wheel_remainder_x:app->wheel_remainder_y;double amount=delta*1.0+remainder;int movement=(int)amount;remainder=amount-movement;int& pos=horizontal?app->view_x:app->view_y;pos=std::clamp(pos-movement,-4096,8192);SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_POS;si.nPos=pos;SetScrollInfo(hwnd,horizontal?SB_HORZ:SB_VERT,&si,TRUE);InvalidateRect(hwnd,nullptr,FALSE);return 0;}
    case WM_RBUTTONUP:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ClientToScreen(hwnd,&p);show_context_menu(hwnd,p);return 0;
    }
    case WM_CONTEXTMENU:{
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        if(p.x==-1&&p.y==-1){RECT r{};GetWindowRect(hwnd,&r);p={(r.left+r.right)/2,(r.top+r.bottom)/2};}
        show_context_menu(hwnd,p);return 0;
    }
    case WM_GESTURE:{
        GESTUREINFO gesture{};gesture.cbSize=sizeof(gesture);
        if(!GetGestureInfo((HGESTUREINFO)lp,&gesture))break;
        if(gesture.dwID==GID_TWOFINGERTAP){
            POINT p{gesture.ptsLocation.x,gesture.ptsLocation.y};
            cs_input_finger_gesture(app->input,CS_GESTURE_TWO_FINGER_TAP,2,p.x,p.y,0,0,1.0f,0.0f,input_timestamp());
            CloseGestureInfoHandle((HGESTUREINFO)lp);show_context_menu(hwnd,p);return 0;
        }
        if(gesture.dwID==GID_PAN){
            POINT current{gesture.ptsLocation.x,gesture.ptsLocation.y};
            if(gesture.dwFlags&GF_BEGIN){app->gesture_pan_last=current;app->gesture_pan_active=true;CsInputEvent e{};e.type=CS_INPUT_GESTURE;e.device=CS_DEVICE_TOUCH;e.source=CS_SOURCE_FINGER;e.gesture=CS_GESTURE_PAN;e.contact_count=1;e.x=current.x;e.y=current.y;e.scale=1.0f;e.timestamp=input_timestamp();submit_native_input(app,e);}
            else if(app->gesture_pan_active){
                int dx=current.x-app->gesture_pan_last.x,dy=current.y-app->gesture_pan_last.y;
                app->gesture_pan_last=current;
                CsInputEvent e{};e.type=CS_INPUT_GESTURE;e.device=CS_DEVICE_TOUCH;e.source=CS_SOURCE_FINGER;e.gesture=CS_GESTURE_PAN;e.contact_count=1;e.x=current.x;e.y=current.y;e.dx=dx;e.dy=dy;e.scale=1.0f;e.timestamp=input_timestamp();submit_native_input(app,e);
                app->view_x=std::clamp(app->view_x-dx,-4096,8192);
                app->view_y=std::clamp(app->view_y-dy,-4096,8192);
                SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_POS;
                si.nPos=app->view_x;SetScrollInfo(hwnd,SB_HORZ,&si,TRUE);
                si.nPos=app->view_y;SetScrollInfo(hwnd,SB_VERT,&si,TRUE);
                InvalidateRect(hwnd,nullptr,FALSE);
            }
            if(gesture.dwFlags&GF_END)app->gesture_pan_active=false;
            CloseGestureInfoHandle((HGESTUREINFO)lp);return 0;
        }
        CloseGestureInfoHandle((HGESTUREINFO)lp);
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    case WM_POINTERDOWN:{
        POINTER_INFO info{};
        if(GetPointerInfo(GET_POINTERID_WPARAM(wp),&info)&&info.pointerType==PT_TOUCH){
            int slot=-1;for(int i=0;i<2;i++)if(!app->touch[i].active){slot=i;break;}
            if(slot>=0){native_pointer_event(app,CS_INPUT_POINTER_DOWN,CS_DEVICE_TOUCH,info.pointerId,info.ptPixelLocation.x,info.ptPixelLocation.y,CS_BUTTON_PRIMARY);auto& t=app->touch[slot];t.id=info.pointerId;t.start=info.ptPixelLocation;t.started=GetTickCount();t.active=true;t.moved=false;if(slot==0){app->long_press_fired=false;app->suppress_touch_click=false;SetTimer(hwnd,TIMER_LONG_PRESS,600,nullptr);}else KillTimer(hwnd,TIMER_LONG_PRESS);}
            return 0;
        }
        break;
    }
    case WM_POINTERUPDATE:{
        POINTER_INFO info{};
        if(GetPointerInfo(GET_POINTERID_WPARAM(wp),&info)&&info.pointerType==PT_TOUCH){native_pointer_event(app,CS_INPUT_POINTER_MOVE,CS_DEVICE_TOUCH,info.pointerId,info.ptPixelLocation.x,info.ptPixelLocation.y);int slot=touch_slot(info.pointerId);if(slot>=0){LONG dx=info.ptPixelLocation.x-app->touch[slot].start.x,dy=info.ptPixelLocation.y-app->touch[slot].start.y;if(dx*dx+dy*dy>144){app->touch[slot].moved=true;if(slot==0)KillTimer(hwnd,TIMER_LONG_PRESS);}}return 0;}
        break;
    }
    case WM_POINTERUP:{
        POINTER_INFO info{};
        if(GetPointerInfo(GET_POINTERID_WPARAM(wp),&info)&&info.pointerType==PT_TOUCH){native_pointer_event(app,CS_INPUT_POINTER_UP,CS_DEVICE_TOUCH,info.pointerId,info.ptPixelLocation.x,info.ptPixelLocation.y,CS_BUTTON_PRIMARY);int slot=touch_slot(info.pointerId);if(slot>=0){LONG dx=info.ptPixelLocation.x-app->touch[slot].start.x,dy=info.ptPixelLocation.y-app->touch[slot].start.y;if(dx*dx+dy*dy>144)app->touch[slot].moved=true;app->touch[slot].active=false;if(slot==0)KillTimer(hwnd,TIMER_LONG_PRESS);}return 0;}
        break;
    }
    case WM_HSCROLL:case WM_VSCROLL:{
        bool horizontal=msg==WM_HSCROLL;int& pos=horizontal?app->view_x:app->view_y;SCROLLINFO si{};si.cbSize=sizeof(si);si.fMask=SIF_ALL;GetScrollInfo(hwnd,horizontal?SB_HORZ:SB_VERT,&si);
        switch(LOWORD(wp)){case SB_LINELEFT:pos=std::max(0,pos-32);break;case SB_LINERIGHT:pos+=32;break;case SB_PAGELEFT:pos=std::max(0,pos-(int)si.nPage);break;case SB_PAGERIGHT:pos+=(int)si.nPage;break;case SB_THUMBTRACK:case SB_THUMBPOSITION:pos=si.nTrackPos;break;case SB_TOP:pos=0;break;case SB_BOTTOM:pos=si.nMax;break;}
        pos=std::clamp(pos,-4096,8192);si.fMask=SIF_POS;si.nPos=pos;SetScrollInfo(hwnd,horizontal?SB_HORZ:SB_VERT,&si,TRUE);InvalidateRect(hwnd,nullptr,FALSE);return 0;
    }
    case WM_DESTROY:if(app->input){cs_input_destroy(app->input);app->input=nullptr;}KillTimer(hwnd,TIMER_FRAME);KillTimer(hwnd,TIMER_LONG_PRESS);KillTimer(hwnd,TIMER_METRICS);app->stopping=true;app->running=false;PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
HMENU make_menu(){
    HMENU root=CreatePopupMenu();
    auto section=[&](const wchar_t* title,HMENU submenu){
        AppendMenuW(root,MF_POPUP,(UINT_PTR)submenu,title);
    };
    HMENU file=CreatePopupMenu();
    AppendMenuW(file,MF_STRING,ID_NEW,L"New project");
    AppendMenuW(file,MF_STRING,ID_DEMO,L"Load built-in demo");
    AppendMenuW(file,MF_SEPARATOR,0,nullptr);
    AppendMenuW(file,MF_STRING,ID_OPEN,L"Open...");
    AppendMenuW(file,MF_STRING,ID_SAVE,L"Save...");
    section(L"File  >",file);

    HMENU edit=CreatePopupMenu();
    AppendMenuW(edit,MF_STRING,ID_UNDO,L"Undo    Ctrl+Z");
    AppendMenuW(edit,MF_STRING,ID_REDO,L"Redo    Ctrl+Y");
    AppendMenuW(edit,MF_SEPARATOR,0,nullptr);
    AppendMenuW(edit,MF_STRING,ID_COPY,L"Copy    Ctrl+C");
    AppendMenuW(edit,MF_STRING,ID_CUT,L"Cut    Ctrl+X");
    AppendMenuW(edit,MF_STRING,ID_PASTE,L"Paste    Ctrl+V");
    AppendMenuW(edit,MF_STRING,ID_DUPLICATE,L"Duplicate    Ctrl+D");
    AppendMenuW(edit,MF_SEPARATOR,0,nullptr);
    AppendMenuW(edit,MF_STRING,ID_GROUP,L"Group selected components");
    AppendMenuW(edit,MF_STRING,ID_UNGROUP,L"Ungroup selected component");
    AppendMenuW(edit,MF_STRING,ID_SELECT_ALL,L"Select all components    Ctrl+A");
    AppendMenuW(edit,MF_STRING,ID_DELETE,L"Delete selected components    Del");
    section(L"Edit  >",edit);

    HMENU simulation=CreatePopupMenu();
    AppendMenuW(simulation,MF_STRING,ID_STEP,L"Step");
    AppendMenuW(simulation,MF_STRING,ID_REVERSE,L"Reverse one step");
    AppendMenuW(simulation,MF_STRING,ID_RUN,app->running?L"Pause    Space":L"Run    Space");
    AppendMenuW(simulation,MF_STRING,ID_RESET,L"Reset");
    section(L"Simulation  >",simulation);

    HMENU components=CreatePopupMenu();
    HMENU sources=CreatePopupMenu(),logic=CreatePopupMenu(),sinks=CreatePopupMenu();
    for(int i=0;i<cs_components_count();i++){
        const CsComponentDescriptor* descriptor=cs_components_get(i);if(!descriptor)continue;
        std::wstring label(descriptor->name,descriptor->name+std::strlen(descriptor->name));
        HMENU category=std::strcmp(descriptor->category,"Sources")==0?sources:
                       std::strcmp(descriptor->category,"Sinks")==0?sinks:logic;
        AppendMenuW(category,MF_STRING,ID_ADD_INPUT+(UINT)descriptor->gate_type,label.c_str());
    }
    AppendMenuW(components,MF_POPUP,(UINT_PTR)sources,L"Sources  >");
    AppendMenuW(components,MF_POPUP,(UINT_PTR)logic,L"Logic  >");
    AppendMenuW(components,MF_POPUP,(UINT_PTR)sinks,L"Sinks  >");
    AppendMenuW(components,MF_SEPARATOR,0,nullptr);
    AppendMenuW(components,MF_STRING,ID_CREATE_CHIP,L"Create custom chip from selection...");
    AppendMenuW(components,MF_STRING,ID_DUPLICATE_CHIP,L"Duplicate selected custom chip");
    AppendMenuW(components,MF_STRING,ID_EDIT_CHIP,L"Edit selected custom chip...");
    section(L"Component library  >",components);

    HMENU view=CreatePopupMenu();
    AppendMenuW(view,MF_STRING,ID_PRESET_DESKTOP,L"Desktop / Resizable");
    AppendMenuW(view,MF_STRING,ID_PRESET_PSP,L"PSP (480 x 272)");
    AppendMenuW(view,MF_STRING,ID_PRESET_ANDROID,L"Android foldable rectangular (320 x 640 folded)");
    AppendMenuW(view,MF_STRING,ID_PRESET_ANDROID_FOLDABLE_SQUARE,L"Android foldable square (320 x 640 folded)");
    AppendMenuW(view,MF_STRING,ID_PRESET_ANDROID_TABLET,L"Android tablet (480 x 768)");
    AppendMenuW(view,MF_STRING,ID_PRESET_ANDROID_SQUARE,L"Android square tablet (600 x 600)");
    AppendMenuW(view,MF_SEPARATOR,0,nullptr);
    AppendMenuW(view,MF_STRING,ID_ZOOM_OUT,L"Zoom out");
    AppendMenuW(view,MF_STRING,ID_ZOOM_IN,L"Zoom in");
    AppendMenuW(view,MF_STRING,ID_FIT_VIEW,L"Fit view");
    section(L"View  >",view);

    HMENU options=CreatePopupMenu();
    AppendMenuW(options,MF_STRING,ID_OPT_MINIMAL,L"Minimal optimization");
    AppendMenuW(options,MF_STRING,ID_OPT_ADVANCED,L"Advanced optimization");
    AppendMenuW(options,MF_SEPARATOR,0,nullptr);
    AppendMenuW(options,MF_STRING,ID_PROFILING,L"Toggle profiling");
    AppendMenuW(options,MF_STRING,ID_PROFILE_REPORT,L"View profiling results...");
    AppendMenuW(options,MF_STRING,ID_PROFILE_RESET,L"Reset profiling counters");
    AppendMenuW(options,MF_STRING,ID_OPT_REPORT,L"View optimization report...");
    section(L"Options  >",options);

    HMENU help=CreatePopupMenu();
    AppendMenuW(help,MF_STRING,ID_FEATURE_GALLERY,L"Feature gallery and tutorials...");
    AppendMenuW(help,MF_STRING,ID_CHECK_UPDATES,L"Check for updates...");
    section(L"Help  >",help);
    return root;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE, PWSTR command,int){
    int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argv&&argc>=5&&wcscmp(argv[1],L"--apply-update")==0){DWORD pid=(DWORD)wcstoul(argv[4],nullptr,10);apply_update_mode(argv[2],argv[3],pid);LocalFree(argv);return 0;}
    if(argv)LocalFree(argv);
    App state;app=&state;state.input=cs_input_create();if(!state.input)return 6;state.vector_canvas=create_windows_vector_canvas(&state);if(!state.vector_canvas){cs_input_destroy(state.input);return 7;}state.smoke=command&&wcsstr(command,L"--smoke-test");state.smoke_demo=command&&wcsstr(command,L"--smoke-test-demo");
    timeBeginPeriod(1);
    SetProcessDPIAware();
    if(!cs_load_builtin_demo(&state.sim))return 5;cs_render_snapshot_capture(&state.sim,&state.snapshot);
    WNDCLASSW wc{};wc.lpfnWndProc=wndproc;wc.hInstance=instance;wc.lpszClassName=L"CPUSimNativeWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.hIcon=LoadIcon(nullptr,IDI_APPLICATION);
    if(!RegisterClassW(&wc))return 2;WNDCLASSW rwc{};rwc.lpfnWndProc=rename_proc;rwc.hInstance=instance;rwc.lpszClassName=L"CPUSimRenameDialog";rwc.hCursor=LoadCursor(nullptr,IDC_ARROW);rwc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);if(!RegisterClassW(&rwc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 2;WNDCLASSW gwc{};gwc.lpfnWndProc=gallery_proc;gwc.hInstance=instance;gwc.lpszClassName=L"CPUSimFeatureGallery";gwc.hCursor=LoadCursor(nullptr,IDC_ARROW);gwc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);if(!RegisterClassW(&gwc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 2;WNDCLASSW uwc{};uwc.lpfnWndProc=update_prompt_proc;uwc.hInstance=instance;uwc.lpszClassName=L"CPUSimUpdatePrompt";uwc.hCursor=LoadCursor(nullptr,IDC_ARROW);uwc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);if(!RegisterClassW(&uwc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 2;
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"CPUSim v0.4.0",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN|WS_HSCROLL|WS_VSCROLL,CW_USEDEFAULT,CW_USEDEFAULT,800,560,nullptr,nullptr,instance,nullptr);
    if(!hwnd)return 3;state.hwnd=hwnd;state.metric_start_time=state.metric_last_time=std::chrono::steady_clock::now();state.metric_last_ticks=state.ticks.load();ShowWindow(hwnd,SW_SHOW);update_window_title(hwnd);UpdateWindow(hwnd);if(state.smoke_demo&&!load_demo(hwnd)){DestroyWindow(hwnd);return 4;}
    state.worker=std::thread(worker_loop,&state);
    if(state.smoke)SetTimer(hwnd,99,2000,nullptr);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(msg.message==WM_TIMER&&msg.wParam==99){DestroyWindow(hwnd);continue;}TranslateMessage(&msg);DispatchMessageW(&msg);}
    state.stopping=true;state.running=false;if(state.worker.joinable())state.worker.join();
    cs_vector_destroy(state.vector_canvas);state.vector_canvas=nullptr;
    cs_input_destroy(state.input);state.input=nullptr;
    timeEndPeriod(1);
    return state.smoke_demo&&!state.demo_loaded?4:(int)msg.wParam;
}
