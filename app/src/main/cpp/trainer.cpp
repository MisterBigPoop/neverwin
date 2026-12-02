// language: C++, file: trainer.cpp, target: Android ARM64, Unity IL2CPP, external root
// *StandFade: ESP (skeleton+HP), Aimbot (smooth), Silent Aim (snap-restore), floating GUI bridge*
// *JNI prefixes MUST match namespace com.b3bl1.trainer and class names exactly*

#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <jni.h>
#include <android/log.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <array>
#include <vector>
#include <string>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "SF", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "SF", __VA_ARGS__)

namespace off {
    constexpr uintptr_t PM_TYPEINFO   = 0x10995B0;
    constexpr uintptr_t CLASS_STATIC  = 0xB8;
    constexpr uintptr_t PM_DICT       = 0x20;
    constexpr uintptr_t PM_HASHSET    = 0x28;
    constexpr uintptr_t CTRL_BIPED    = 0x30;
    constexpr uintptr_t CTRL_LOCAL    = 0x44;
    constexpr uintptr_t CTRL_AIM      = 0x50;
    constexpr uintptr_t CTRL_STATS    = 0x70;
    constexpr uintptr_t CTRL_TEAM     = 0x90;
    constexpr uintptr_t CTRL_MAINCAM  = 0xB0;
    constexpr uintptr_t CTRL_TRANSFORM= 0xC8;
    constexpr uintptr_t STATS_HP      = 0x10;
    constexpr uintptr_t STATS_MAXHP   = 0x14;
    constexpr uintptr_t TF_CACHED     = 0x10;
    constexpr uintptr_t TF_DATA       = 0x38;
    constexpr uintptr_t TF_INDEX      = 0x40;
    constexpr uintptr_t DATA_ENTRIES  = 0x18;
    constexpr uintptr_t ENTRY_SIZE    = 0x30;
    constexpr uintptr_t CAM_VIEW      = 0x70;
    constexpr uintptr_t CAM_PROJ      = 0xB0;
    constexpr uintptr_t AIM_PITCH     = 0xA8;
    constexpr uintptr_t AIM_YAW       = 0xAC;
}

enum Bone : int { Head=0, Neck, Spine1, Spine2, LS, LUA, LFA, LH, RS, RUA, RFA, RH,
    Hip, LUL, LL, LF, RUL, RL, RF, BONE_COUNT };
static const uint32_t kBoneOff[BONE_COUNT] = {
    0x18,0x20,0x28,0x30,0x38,0x40,0x48,0x50,0x58,0x60,0x68,0x70,
    0x78,0x80,0x88,0x90,0x98,0xA0,0xA8 };

struct Vec3 { float x=0,y=0,z=0; };
struct Vec4 { float x=0,y=0,z=0,w=0; };
using Mat4 = float[16];

static const int kConn[][2] = {{0,1},{1,2},{2,3},{3,12},{12,13},{13,14},{14,15},
    {12,16},{16,17},{17,18},{2,4},{4,5},{5,6},{6,7},{2,8},{8,9},{9,10},{10,11}};

class RootMem {
    int fd = -1;
    std::mutex mtx;
public:
    ~RootMem() { if (fd>=0) close(fd); }
    bool Open(int pid) {
        char p[64]; snprintf(p, sizeof(p), "/proc/%d/mem", pid);
        fd = open(p, O_RDWR);
        return fd >= 0;
    }
    bool Read(uintptr_t addr, void* buf, size_t n) {
        if (fd<0 || !buf || n==0) return false;
        std::lock_guard<std::mutex> lk(mtx);
        return pread(fd, buf, n, addr) == (ssize_t)n;
    }
    bool Write(uintptr_t addr, const void* buf, size_t n) {
        if (fd<0 || !buf || n==0) return false;
        std::lock_guard<std::mutex> lk(mtx);
        return pwrite(fd, buf, n, addr) == (ssize_t)n;
    }
    uintptr_t Ptr(uintptr_t a){ uintptr_t v=0; Read(a,&v,8); return v; }
    float F32(uintptr_t a){ float v=0; Read(a,&v,4); return v; }
    uint8_t U8(uintptr_t a){ uint8_t v=0; Read(a,&v,1); return v; }
    int32_t I32(uintptr_t a){ int32_t v=0; Read(a,&v,4); return v; }
};

struct Player {
    uintptr_t ctrl=0; Vec3 pos{}; float hp=0,maxhp=0; uint8_t team=0;
    bool local=false; Vec3 bones[BONE_COUNT]{}; bool skelOk=false; bool alive=false;
};
static RootMem g_mem;
static uintptr_t g_il2cpp=0, g_pm=0;
static std::vector<Player> g_players;
static std::mutex g_gm;
static std::atomic<bool> g_run{false};
static float g_sw=0, g_sh=0;

struct Cfg { std::atomic<bool> esp{true}, aim{false}, silent{false};
             std::atomic<float> fov{100.f}, smooth{0.3f}; };
static Cfg g_cfg;

static int FindGamePid() {
    DIR* d = opendir("/proc"); if (!d) return 0;
    dirent* e;
    while ((e = readdir(d))) {
        if (e->d_name[0] < '0' || e->d_name[0] > '9') continue;
        char p[64]; snprintf(p,sizeof(p),"/proc/%s/cmdline",e->d_name);
        FILE* f = fopen(p,"rb"); if (!f) continue;
        char buf[256]={}; size_t r = fread(buf,1,255,f); fclose(f);
        if (r>0 && strstr(buf,"com.b3bl1.standfade")) { int pid=atoi(e->d_name); closedir(d); return pid; }
    }
    closedir(d); return 0;
}

static uintptr_t FindLibBase(int pid, const char* name) {
    char p[64]; snprintf(p,sizeof(p),"/proc/%d/maps",pid);
    FILE* f = fopen(p,"r"); if (!f) return 0;
    char line[512]; uintptr_t base=0;
    while (fgets(line,sizeof(line),f))
        if (strstr(line,name) && strstr(line,"r-xp")) { sscanf(line,"%lx",&base); break; }
    fclose(f); return base;
}

static Vec3 ReadWorld(uintptr_t tf) {
    if (!tf) return {};
    uintptr_t it = g_mem.Ptr(tf + off::TF_CACHED); if (!it) return {};
    uintptr_t data = g_mem.Ptr(it + off::TF_DATA); if (!data) return {};
    uint32_t idx = (uint32_t)(g_mem.Ptr(it + off::TF_INDEX) & 0xFFFFFFFF);
    if (idx > 0x10000) return {};
    uintptr_t ent = g_mem.Ptr(data + off::DATA_ENTRIES); if (!ent) return {};
    Vec4 v{}; if (!g_mem.Read(ent + (uintptr_t)idx*off::ENTRY_SIZE, &v, 16)) return {};
    return {v.x, v.y, v.z};
}

static bool W2S(const Mat4& v, const Mat4& p, float w, float h, const Vec3& wp, Vec3& o) {
    float x = v[0]*wp.x+v[1]*wp.y+v[2]*wp.z+v[3];
    float y = v[4]*wp.x+v[5]*wp.y+v[6]*wp.z+v[7];
    float z = v[8]*wp.x+v[9]*wp.y+v[10]*wp.z+v[11];
    float q = v[12]*wp.x+v[13]*wp.y+v[14]*wp.z+v[15];
    float cx=p[0]*x+p[1]*y+p[2]*z+p[3]*q, cy=p[4]*x+p[5]*y+p[6]*z+p[7]*q, cw=p[12]*x+p[13]*y+p[14]*z+p[15]*q;
    if (cw < 0.001f || cw > 10000.f) return false;
    o.x=(cx/cw+1)*0.5f*w; o.y=(1-cy/cw)*0.5f*h; o.z=cw; return true;
}

static void PollPlayers() {
    std::lock_guard<std::mutex> lk(g_gm);
    g_players.clear();
    if (!g_pm) return;
    uintptr_t hs = g_mem.Ptr(g_pm + off::PM_HASHSET);
    if (!hs) return;
    uintptr_t list = g_mem.Ptr(hs + 0x10);
    if (!list) return;
    int32_t cnt = g_mem.I32(list + 0x18);
    if (cnt <= 0 || cnt > 64) return;
    uintptr_t data = g_mem.Ptr(list + 0x20);
    if (!data) return;
    for (int32_t i = 0; i < cnt; i++) {
        uintptr_t ctrl = g_mem.Ptr(data + i*8);
        if (!ctrl) continue;
        Player p; p.ctrl = ctrl;
        p.local = g_mem.U8(ctrl+off::CTRL_LOCAL) != 0;
        uintptr_t st = g_mem.Ptr(ctrl+off::CTRL_STATS);
        p.hp = st ? g_mem.F32(st+off::STATS_HP) : 0;
        p.maxhp = st ? g_mem.F32(st+off::STATS_MAXHP) : 100;
        p.team = g_mem.U8(ctrl+off::CTRL_TEAM);
        p.alive = p.hp > 0;
        uintptr_t tf = g_mem.Ptr(ctrl+off::CTRL_TRANSFORM);
        p.pos = ReadWorld(tf);
        uintptr_t bip = g_mem.Ptr(ctrl+off::CTRL_BIPED);
        if (bip) {
            p.skelOk=true;
            for (int b=0;b<BONE_COUNT;b++) {
                uintptr_t bt = g_mem.Ptr(bip + kBoneOff[b]);
                if (bt) p.bones[b] = ReadWorld(bt); else p.skelOk=false;
            }
        }
        g_players.push_back(p);
    }
}

struct Silent { bool armed=false; float sp=0, sy=0;
    std::chrono::steady_clock::time_point t; };
static Silent g_sil;

static void AimTick() {
    if (!g_cfg.aim.load() && !g_cfg.silent.load()) return;
    std::lock_guard<std::mutex> lk(g_gm);
    const Player* loc=nullptr; for (auto& p:g_players) if (p.local) { loc=&p; break; }
    if (!loc) return;
    uintptr_t pmc=g_mem.Ptr(loc->ctrl+off::CTRL_MAINCAM);
    if (!pmc) return;
    uintptr_t cam
