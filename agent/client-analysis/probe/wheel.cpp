#include <cstdint>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define API EMSCRIPTEN_KEEPALIVE
#else
#include <cstdio>
#define API
#endif

static double acc;
extern "C" {
API void cp6_mouse_wheel(double delta){ acc+=delta; }
API double read_wheel(){ return acc; }
API void reset_wheel(){ acc=0; }
API double normalized(double dy,int mode,double wy){
    double x=dy/175;
    if(wy!=0 ? wy==-3*dy : mode==0)x*=3;
    if(mode==1)x/=18;
    if(mode==2)x/=1000;
    return x;
}
API void on_wheel(double dy,int mode,double wy){ cp6_mouse_wheel(normalized(dy,mode,wy)); }
}
#ifdef DEMO_WEB
EM_JS(void, bind_wheel, (), {
    window.addEventListener('wheel', function(ev) {
        _on_wheel(ev.deltaY,ev.deltaMode,ev.wheelDeltaY || 0);
    });
});
EM_JS(void, show_wheel, (double x), {
    document.getElementById('sum').textContent=String(x);
});
static void tick(){ show_wheel(read_wheel()); reset_wheel(); }
int main(){
    bind_wheel();
    tick();
    emscripten_set_main_loop(tick,0,0);
    emscripten_exit_with_live_runtime();
}
#elif !defined(__EMSCRIPTEN__)
int main(){
    double dy,wy;int mode,clear;
    while(std::scanf("%lf%d%lf%d",&dy,&mode,&wy,&clear)==4){
        if(clear)reset_wheel();
        on_wheel(dy,mode,wy);
        std::printf("%.17g\n",read_wheel());
    }
}
#endif
