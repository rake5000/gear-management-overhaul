#undef NDEBUG
#include <assert.h>
#include "gear_management.c"
static unsigned capture_calls;static int capture_value;static bool capture_fail;
static DK2ML_Status capture_mock(int active){capture_calls++;capture_value=active;return capture_fail?DK2ML_ERROR:DK2ML_OK;}
static unsigned button_calls,button_ex_calls;
static bool button_available,button_ex_available,button_exact_available;
static bool button_mock(const char *label,const PM_Vec2 *size){
 assert(!strcmp(label,"Test")&&size->x==0&&size->y==0);++button_calls;return true;
}
static bool button_ex_mock(const char *label,const PM_Vec2 *size,int flags){
 assert(!strcmp(label,"Test")&&size->x==0&&size->y==0&&flags==0);++button_ex_calls;return true;
}
static void *resolve_mock(const char *name){
 if(!strcmp(name,"?Button@ImGui@@YA_NPEBDAEBUImVec2@@@Z"))return button_exact_available?(void *)button_mock:NULL;
 if(!strcmp(name,"ImGui::Button"))return button_available?(void *)button_mock:NULL;
 if(!strcmp(name,"ImGui::ButtonEx"))return button_ex_available?(void *)button_ex_mock:NULL;
 return NULL;
}
static void quiet_log(const char *fmt,...){(void)fmt;}
static void test_button_compatibility(void){
 DK2ML_API mock={0};mock.ResolveSymbol=resolve_mock;mock.Log=quiet_log;loader=&mock;
 button_available=false;button_ex_available=true;
 assert(pm_bind_button()&&pm_button("Test")&&button_ex_calls==1&&button_calls==0);
 button_available=true;button_ex_available=false;
 assert(pm_bind_button()&&pm_button("Test")&&button_calls==1&&button_ex_calls==1);
 button_ex_available=true;
 assert(pm_bind_button()&&pm_button("Test")&&button_calls==2&&button_ex_calls==1);
 // DK2 1.15: exact Button signature alone, with ButtonEx absent.
 button_available=false;button_ex_available=false;button_exact_available=true;
 assert(pm_bind_button()&&pm_button("Test")&&button_calls==3&&button_ex_calls==1);
 // Exact Button takes precedence even if the legacy entry also exists.
 button_ex_available=true;
 assert(pm_bind_button()&&pm_button("Test")&&button_calls==4&&button_ex_calls==1);
 button_exact_available=false;button_ex_available=false;
 assert(!pm_bind_button()&&!pm_button("Test"));
 puts("PASS: legacy ButtonEx, plain Button, DK2 1.15 exact Button, reference ABI, default flags and unavailable-symbol rejection.");
}
int main(void){
 test_button_compatibility();
 DK2ML_API mock={0};mock.CaptureGameInput=capture_mock;loader=&mock;
 int manager_object=0;void *manager=&manager_object;pm_gui_manager=&manager;
 DK2ML_Regs regs={0};regs.rcx=(uintptr_t)manager;layout_active=true;
 // Immediate protection on opening, without an ImGui hover/capture flag.
 pm_open=true;pm_capture_input(true);assert(pm_captured&&capture_calls==1&&capture_value==1);
 assert(pm_gui_input_pre(&regs,NULL)==DK2ML_SKIP_ORIGINAL&&regs.rax==1);
 pm_capture_input(true);assert(capture_calls==1);
 // Unrelated GUI manager calls are never swallowed.
 regs.rcx=0;assert(pm_gui_input_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL);regs.rcx=(uintptr_t)manager;
 // A close click remains protected through that input update, then releases.
 pm_open=false;assert(pm_gui_input_pre(&regs,NULL)==DK2ML_SKIP_ORIGINAL);
 pm_frame(NULL,NULL);assert(!pm_captured&&capture_calls==2&&capture_value==0);
 assert(pm_gui_input_pre(&regs,NULL)==DK2ML_CALL_ORIGINAL);
 // Failed capture is retried; cached state must not claim it succeeded.
 capture_fail=true;pm_capture_input(true);assert(!pm_captured);
 capture_fail=false;pm_capture_input(true);assert(pm_captured);pm_capture_input(false);
 // First opening can draw before disk IO. Reopening a cached library does not
 // enqueue another scan; explicit Refresh still calls pm_reload directly.
 pm_library_loaded=false;pm_request_library();assert(pm_reload_pending&&pm_reload_wait==1);
 assert(!pm_load_due());assert(pm_load_due());assert(!pm_load_due());
 pm_library_loaded=true;pm_request_library();assert(!pm_reload_pending&&!pm_load_due());
 puts("PASS: modal input without hover flags, manager scoping, close-click drain, capture retry, deferred first load and cached reopen.");
 return 0;
}
