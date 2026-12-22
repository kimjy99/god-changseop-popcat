#include <stddef.h>
#include <stdint.h>
#include <uchar.h>

typedef void *Handle;
typedef uintptr_t WParam;
typedef intptr_t LParam;
typedef intptr_t LResult;

typedef struct { int32_t x, y; } Point;
typedef struct { int32_t width, height; } Size;
typedef struct { int32_t left, top, right, bottom; } Rect;
typedef struct { uint8_t operation, flags, opacity, alpha; } Blend;
typedef struct { uint32_t size; int32_t width, height; uint16_t planes, bits; uint32_t compression, image_size;
                 int32_t xppm, yppm; uint32_t used, important, color; } BitmapInfo;
typedef struct {
    uint32_t size, style;
    LResult (*proc)(Handle, uint32_t, WParam, LParam);
    int32_t class_extra, window_extra;
    Handle instance, icon, cursor, brush;
    const char16_t *menu_name, *class_name;
    Handle small_icon;
} WindowClass;
typedef struct { Handle window; uint32_t message; WParam wparam; LParam lparam;
                 uint32_t time; Point point; uint32_t private_data; } Message;

_Static_assert(sizeof(WindowClass) == 80, "WNDCLASSEXW must match Windows x64");
_Static_assert(sizeof(Message) == 48, "MSG must match Windows x64");
_Static_assert(sizeof(BitmapInfo) == 44, "BITMAPINFO layout");

extern Handle GetModuleHandleW(const char16_t *);
extern void ExitProcess(uint32_t) __attribute__((noreturn));
extern uint64_t GetTickCount64(void);

extern int SetProcessDPIAware(void);
extern Handle LoadCursorW(Handle, const char16_t *);
extern uint16_t RegisterClassExW(const WindowClass *);
extern Handle CreateWindowExW(uint32_t, const char16_t *, const char16_t *, uint32_t,
    int, int, int, int, Handle, Handle, Handle, void *);
extern int SystemParametersInfoW(uint32_t, uint32_t, void *, uint32_t);
extern int ShowWindow(Handle, int);
extern int SetWindowPos(Handle, Handle, int, int, int, int, uint32_t);
extern int UpdateLayeredWindow(Handle, Handle, const Point *, const Size *, Handle, const Point *,
    uint32_t, const Blend *, uint32_t);
extern uintptr_t SetTimer(Handle, uintptr_t, uint32_t, void *);
extern int KillTimer(Handle, uintptr_t);
extern short GetAsyncKeyState(int);
extern LResult DefWindowProcW(Handle, uint32_t, WParam, LParam);
extern int DestroyWindow(Handle);
extern void PostQuitMessage(int);
extern int GetMessageW(Message *, Handle, uint32_t, uint32_t);
extern int TranslateMessage(const Message *);
extern LResult DispatchMessageW(const Message *);
extern int MessageBoxW(Handle, const char16_t *, const char16_t *, uint32_t);

extern Handle CreateCompatibleDC(Handle);
extern Handle CreateDIBSection(Handle, const BitmapInfo *, uint32_t, void **, Handle, uint32_t);
extern Handle SelectObject(Handle, Handle);
extern int DeleteObject(Handle);
extern int DeleteDC(Handle);

extern const uint8_t closed_pixels[], open_pixels[];
enum { FRAME_SIZE=320, TIMER_ID=1 };
enum { WM_DESTROY=2, WM_KEYDOWN=0x100, WM_TIMER=0x113, WM_NCHITTEST=0x84, WM_CLOSE=0x10 };
enum { HTCAPTION=2, HTCLIENT=1, VK_ESCAPE=27 };
enum { WS_POPUP=0x80000000u, WS_SYSMENU=0x00080000u, WS_EX_LAYERED=0x00080000u,
       WS_EX_APPWINDOW=0x00040000u, WS_EX_TOPMOST=0x00000008u };
enum { SW_SHOWNOACTIVATE=4, SPI_GETWORKAREA=0x30, ULW_ALPHA=2 };

typedef struct { Handle dc, image, previous; } Frame;
static Frame closed_frame, open_frame;
static uint64_t hold_until;
static int mouth_open;

static void destroy_frame(Frame *frame) {
    if (frame->dc && frame->previous && frame->previous!=(Handle)(intptr_t)-1)
        SelectObject(frame->dc,frame->previous);
    if (frame->image) DeleteObject(frame->image);
    if (frame->dc) DeleteDC(frame->dc);
    frame->dc=NULL; frame->image=NULL; frame->previous=NULL;
}

static int make_frame(Frame *frame,const uint8_t *rgba) {
    const BitmapInfo info={40,FRAME_SIZE,-FRAME_SIZE,1,32,0,0,0,0,0,0,0};
    uint8_t *bgra=NULL;
    frame->dc=CreateCompatibleDC(NULL);
    if (!frame->dc) return 0;
    frame->image=CreateDIBSection(frame->dc,&info,0,(void **)&bgra,NULL,0);
    if (!frame->image || !bgra) return 0;
    frame->previous=SelectObject(frame->dc,frame->image);
    if (!frame->previous || frame->previous==(Handle)(intptr_t)-1) return 0;
    for (size_t offset=0;offset<FRAME_SIZE*FRAME_SIZE*4u;offset+=4) {
        unsigned alpha=rgba[offset+3];
        bgra[offset]=(uint8_t)((rgba[offset+2]*alpha+127)/255);
        bgra[offset+1]=(uint8_t)((rgba[offset+1]*alpha+127)/255);
        bgra[offset+2]=(uint8_t)((rgba[offset]*alpha+127)/255);
        bgra[offset+3]=(uint8_t)alpha;
    }
    return 1;
}

static int draw_frame(Handle window) {
    const Size size={FRAME_SIZE,FRAME_SIZE};
    const Point origin={0,0};
    const Blend blend={0,0,255,1};
    const Frame *frame=mouth_open ? &open_frame : &closed_frame;
    return UpdateLayeredWindow(window,NULL,NULL,&size,frame->dc,&origin,0,&blend,ULW_ALPHA);
}

static int key_down(void) {
    for (int key=8;key<=254;key++) {
        if (key>=0xc3 && key<=0xda) continue; // gamepad virtual keys
        if (GetAsyncKeyState(key)<0) return 1;
    }
    return 0;
}

static LResult window_proc(Handle window,uint32_t message,WParam wparam,LParam lparam) {
    if (message==WM_TIMER && wparam==TIMER_ID) {
        const int pressed=key_down();
        const uint64_t now=GetTickCount64();
        if (pressed && !mouth_open) hold_until=now+55;
        const int next=pressed || now<hold_until;
        if (next!=mouth_open) {
            mouth_open=next;
            draw_frame(window);
        }
        return 0;
    }
    if (message==WM_NCHITTEST) {
        LResult hit=DefWindowProcW(window,message,wparam,lparam);
        return hit==HTCLIENT ? HTCAPTION : hit;
    }
    if ((message==WM_KEYDOWN && wparam==VK_ESCAPE) || message==WM_CLOSE) {
        DestroyWindow(window);
        return 0;
    }
    if (message==WM_DESTROY) {
        KillTimer(window,TIMER_ID);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window,message,wparam,lparam);
}

void player_entry(void) {
    const char16_t *name=u"\uc2e0\ucc3d\uc12d PopCat";
    const char16_t *class_name=u"ShinChangseopPopCatWindow";
    const Handle instance=GetModuleHandleW(NULL);
    Handle window=NULL;
    int status=1;
    SetProcessDPIAware();

    WindowClass wc={0};
    wc.size=sizeof(wc);
    wc.proc=window_proc;
    wc.instance=instance;
    wc.cursor=LoadCursorW(NULL,(const char16_t *)(uintptr_t)32512);
    wc.class_name=class_name;
    if (!RegisterClassExW(&wc)) goto cleanup;
    if (!make_frame(&closed_frame,closed_pixels) || !make_frame(&open_frame,open_pixels)) goto cleanup;

    Rect area={0,0,1024,768};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    const int x=area.right-area.left>FRAME_SIZE+16 ? area.right-FRAME_SIZE-16 : area.left;
    const int y=area.bottom-area.top>FRAME_SIZE+16 ? area.bottom-FRAME_SIZE-16 : area.top;
    window=CreateWindowExW(WS_EX_LAYERED|WS_EX_APPWINDOW|WS_EX_TOPMOST,class_name,name,
                           WS_POPUP|WS_SYSMENU,x,y,FRAME_SIZE,FRAME_SIZE,NULL,NULL,instance,NULL);
    if (!window || !draw_frame(window) || !SetTimer(window,TIMER_ID,12,NULL)) goto cleanup;
    ShowWindow(window,SW_SHOWNOACTIVATE);
    Message msg;
    int result;
    while ((result=GetMessageW(&msg,NULL,0,0))>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (result==0) {
        status=0;
        window=NULL;
    }

cleanup:
    if (window) DestroyWindow(window);
    destroy_frame(&open_frame);
    destroy_frame(&closed_frame);
    if (status) MessageBoxW(NULL,u"Could not start the avatar window.",name,0x10);
    ExitProcess((uint32_t)status);
}
