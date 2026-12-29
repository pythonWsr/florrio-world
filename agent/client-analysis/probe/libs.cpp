// Independent toolchain smoke test. No inputs from the original application.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <zlib.h>
#if defined(__EMSCRIPTEN__)
#include <emscripten/version.h>
#include <SDL2/SDL_version.h>
#endif
int main(){
    std::printf("C++ %ld ptr=%zu string=%zu vector=%zu zlib=%s\n",long(__cplusplus),sizeof(void*),sizeof(std::string),sizeof(std::vector<int>),zlibVersion());
#ifdef _LIBCPP_ABI_VERSION
    std::printf("libc++ ABI=%d\n",_LIBCPP_ABI_VERSION);
#endif
#ifdef __EMSCRIPTEN__
    SDL_version v{};
    SDL_GetVersion(&v);
    std::printf("emscripten %d.%d.%d SDL %d.%d.%d\n",__EMSCRIPTEN_major__,__EMSCRIPTEN_minor__,__EMSCRIPTEN_tiny__,v.major,v.minor,v.patch);
#endif
    unsigned char src[]={1,0,0,0,2,0,0,0},buf[128]{},dst[16]{};
    z_stream s{};
    if(deflateInit2(&s,6,Z_DEFLATED,31,8,Z_DEFAULT_STRATEGY)!=Z_OK)return 1;
    s.next_in=src;s.avail_in=sizeof src;s.next_out=buf;s.avail_out=sizeof buf;
    if(deflate(&s,Z_FINISH)!=Z_STREAM_END)return 2;
    auto n=s.total_out;deflateEnd(&s);
    s={};
    if(inflateInit2(&s,31)!=Z_OK)return 3;
    s.next_in=buf;s.avail_in=n;s.next_out=dst;s.avail_out=sizeof dst;
    bool ok=inflate(&s,Z_FINISH)==Z_STREAM_END&&s.total_out==sizeof src&&!s.avail_in&&!std::memcmp(src,dst,sizeof src);
    inflateEnd(&s);
    std::puts(ok?"PASS gzip":"FAIL gzip");
    return ok?0:4;
}
