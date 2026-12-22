#undef NDEBUG
#include <assert.h>
#include "gear_management.c"
static unsigned capture_calls;static int capture_value;static bool capture_fail;
static DK2ML_Status capture_mock(int active){capture_calls++;capture_value=active;return capture_fail?DK2ML_ERROR:DK2ML_OK;}
static unsigned button_calls,button_lookups;
static bool button_available;
static bool button_mock(const char *label,const PM_Vec2 *size){
 assert(!strcmp(label,"Test")&&size->x==0&&size->y==0);++button_calls;return true;
}
static void *resolve_mock(const char *name){
 assert(!strcmp(name,"ImGui::Button"));++button_lookups;
 return button_available?(void *)button_mock:NULL;
}
static void quiet_log(const char *fmt,...){(void)fmt;}
static void test_button_binding(void){
 DK2ML_API mock={0};mock.ResolveSymbol=resolve_mock;mock.Log=quiet_log;loader=&mock;
 button_available=true;
 assert(pm_bind_button()&&pm_button("Test")&&button_calls==1&&button_lookups==1);
 button_available=false;
 assert(!pm_bind_button()&&!pm_button("Test")&&button_calls==1&&button_lookups==2);
 puts("PASS: DK2 1.15 preset button binding, reference ABI and missing-symbol rejection.");
}
static bool gear_visible;
static int gear_shown(void *screen) { return screen != NULL && gear_visible; }
static void test_notice_at_click(void) {
 unsigned char context[0x4038]={0}, viewport[20]={0};
 const NoticeVec origin={0,0}, size={1600,900}, cursor={1500,800};
 const int32_t count=1;
 void *view=viewport, **views=&view;
 context[0x3db4]=1;
 memcpy(context+0x4028,&count,sizeof count);
 memcpy(context+0x4030,&views,sizeof views);
 memcpy(viewport+4,&origin,sizeof origin);
 memcpy(viewport+12,&size,sizeof size);
 assert(notice_position_115(context,&cursor));
 NoticeVec anchor,pivot;
 memcpy(&anchor,context+0x3f30+16,sizeof anchor);
 memcpy(&pivot,context+0x3f30+24,sizeof pivot);
 assert(anchor.x==1488 && anchor.y==792 && pivot.x==1 && pivot.y==1);
 assert(!notice_position_115(context,&cursor)); // Preserve another window's pending data.
}
int main(void){
 test_button_binding();
 test_notice_at_click();
 DK2ML_API mock={0};mock.CaptureGameInput=capture_mock;mock.GuiIsShown=gear_shown;loader=&mock;
 int manager_object=0;void *manager=&manager_object;pm_gui_manager=&manager;
 void *screen=&manager_object, *game_gui=&screen;
 pm_game_gui=&game_gui;pm_gui_screen=0;gear_visible=true;
 unsigned char io[2]={0};void *imgui=io;
 pm_imgui_context=&imgui;pm_imgui_io=0;pm_imgui_mouse_capture=0;pm_imgui_keyboard_capture=1;
 DK2ML_Regs regs={0};regs.rcx=(uintptr_t)manager;layout_active=true;

 pm_open_window(NULL,0,0,NULL);
 assert(pm_open && !pm_captured && capture_calls==0);
 assert(pm_gui_input_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL);
 io[0]=1;pm_capture_input(pm_wants_input());
 assert(pm_captured && capture_calls==1 && capture_value==1);
 assert(pm_gui_input_pre(&regs,NULL)==DK2ML_SKIP_ORIGINAL && regs.rax==1);
 regs.rcx=0;assert(pm_gui_input_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL);regs.rcx=(uintptr_t)manager;
 io[0]=0;io[1]=1;pm_capture_input(pm_wants_input());assert(pm_captured && capture_calls==1);
 io[1]=0;pm_capture_input(pm_wants_input());
 assert(pm_open && !pm_captured && capture_calls==2 && capture_value==0);
 assert(pm_gui_input_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL);

 pm_open_window(NULL,0,0,NULL);assert(!pm_open);
 pm_open_window(NULL,0,0,NULL);assert(pm_open);
 gear_visible=false;pm_frame(NULL,NULL);assert(!pm_open && !pm_captured);
 // Failed capture is retried; cached state must not claim it succeeded.
 capture_fail=true;pm_capture_input(true);assert(!pm_captured);
 capture_fail=false;pm_capture_input(true);assert(pm_captured);pm_capture_input(false);
 // First opening can draw before disk IO. Reopening a cached library does not
 // enqueue another scan; explicit Refresh still calls pm_reload directly.
 pm_library_loaded=false;pm_request_library();assert(pm_reload_pending&&pm_reload_wait==1);
 assert(!pm_load_due());assert(pm_load_due());assert(!pm_load_due());
 pm_library_loaded=true;pm_request_library();assert(!pm_reload_pending&&!pm_load_due());
 puts("PASS: non-modal input, button toggle, gear close, capture retry, deferred loading, and click-positioned notice.");
 return 0;
}
