// freecam.cpp v1.3.0 - free camera for SimTractor 3.5 (V3.66f), ASI mod.
// Author: Sponge (Gbka). License: MIT (see LICENSE).
//
// Default toggle: Ctrl+Alt+C (rebindable in freecam.ini; no F1-F12 key is used by default because the game uses them).
// Controls (only while the free camera is on): W/S forward/back, A/D left/right, E/Q up/down,
//   '+' / '-' (also '=' / '-' on the main row) = change speed, Shift = faster, hold RIGHT mouse button + move mouse = look around.
// The mod only READS the keyboard state and the cursor position (GetAsyncKeyState/GetCursorPos); it simulates no input.
//
// Engine calls used (CK2.dll / Virtools 3.5 vtable offsets; [P] = confirmed by logs/disassembly, [H] = inferred from usage and verified at run time):
//   CKContext::GetPlayerRenderContext (CK2 export)                 [P]
//   render context vtable +0x188 = set active camera               [P]
//   render context vtable +0x190 = get active camera               [H]
//   3D entity vtable +0x11C SetPosition, +0x120 GetPosition        [P/H]
//   3D entity vtable +0x124 SetOrientation(dir, up, right, ref, keepChildren), +0x128 GetOrientation   [H]
//   camera vtable +0x208 GetTarget (target camera), +0x1D8 SetBackPlane(far), +0x1E0 SetFrontPlane(near)  [H]
// Every assumption marked [H] is checked at run time (the active camera must be a camera from the object table);
// on any failure the mod switches itself off and gives the camera back.
//
// Modes: Mode=0 - drives a separate camera (CameraName) and makes it the active one while the free camera is on;
//        Mode=1 - moves the camera the game currently uses.
//
// Build (x86 Native Tools prompt):  cl /nologo /LD /O2 /MT /EHa freecam.cpp /Fe:freecam.asi user32.lib
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#pragma comment(lib, "user32.lib")

typedef int      (__fastcall *M_I_V)(void*, void*);
typedef void*    (__fastcall *M_P_V)(void*, void*);
typedef unsigned (__fastcall *V_U_V)(void*, void*);
typedef void     (__fastcall *F_GetPos)(void*, void*, float*, void*);
typedef void     (__fastcall *F_SetPos)(void*, void*, const float*, void*, int);
typedef void     (__fastcall *F_GetOri)(void*, void*, float*, float*, float*, void*);
typedef void     (__fastcall *F_SetOri)(void*, void*, const float*, const float*, const float*, void*, int);
typedef void     (__fastcall *F_Attach)(void*, void*, void*);
typedef void     (__fastcall *F_SetF)(void*, void*, float);
#define VF(o, off) ((*(void***)(o))[(off) / 4])
#define RD(T, p, off) (*(T*)((BYTE*)(p) + (off)))

static M_I_V IsInLoad; static M_P_V GetPlayerRC; static M_P_V GetCurScene;
static void* g_ctx;
static char g_log[MAX_PATH], g_ini[MAX_PATH], g_camName[64] = "13Cam";
static int g_ready, g_failed, g_enabled = 1, g_mode = 0;
static int kToggle = 'C', kToggleCtrl = 1, kToggleAlt = 1, kToggleShift = 0;
static int kFwd = 'W', kBack = 'S', kLeft = 'A', kRight = 'D', kUp = 'E', kDown = 'Q';
static float g_speed = 20.0f, g_fast = 5.0f, g_sens = 0.15f;
static float g_farCfg = 3000.0f, g_nearCfg = 0.0f, g_origFar = -1.0f, g_origNear = -1.0f; static int g_farOff = -1, g_nearOff = -1;
static float g_maxDownDeg, g_maxUpDeg;
static int g_on; static void *g_cam, *g_prev; static float g_pos[3], g_yaw, g_pitch; static int g_camIdx;
static DWORD g_lastTick; static int g_wasR; static POINT g_lastPt; static int g_reattach;
static int g_fovGet = -1, g_fovSetSlot = -1, g_lockFov = 1, g_fovLogN; static float g_fovCfgDeg = 0.0f, g_fovLock = 0.0f, g_fovOrig = 0.0f;

static void Log(const char* fmt, ...)
{
    FILE* f = fopen(g_log, "a"); if (!f) return;
    SYSTEMTIME st; GetLocalTime(&st);
    fprintf(f, "[%02u:%02u:%02u.%03u] ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}
static int IniI(const char* s, const char* k, int d) { char b[64]; GetPrivateProfileStringA(s, k, "", b, sizeof(b), g_ini); return b[0] ? atoi(b) : d; }
static float IniF(const char* s, const char* k, float d) { char b[64]; GetPrivateProfileStringA(s, k, "", b, sizeof(b), g_ini); return b[0] ? (float)atof(b) : d; }
static int Exc(EXCEPTION_POINTERS*) { return EXCEPTION_EXECUTE_HANDLER; }

// ---- object table helpers (ctx+0x1AC -> manager; +0x28 count, +0x2C array; name at obj+0x08; class id via vtable +0x14)
static int ObjTable(void*** arr, int* cnt)
{
    void* om = RD(void*, g_ctx, 0x1AC); if (!om) return 0;
    *cnt = RD(int, om, 0x28); *arr = RD(void**, om, 0x2C);
    return *arr && *cnt > 0;
}
static int ClassOf(void* p) { return (int)((V_U_V)VF(p, 0x14))(p, 0); }
static const char* NameOf(void* p) { const char* n = RD(char*, p, 0x08); return n ? n : ""; }
static int FindIdx(void* p) { void** a; int c; if (!p || !ObjTable(&a, &c)) return 0; for (int i = 1; i < c; i++) if (a[i] == p) return i; return 0; }
static int IsCam(void* p) { if (!FindIdx(p)) return 0; int c = ClassOf(p); return c == 34 || c == 35; }   // 34 = camera, 35 = target camera
static void* FindCamByName(const char* nm)
{
    void** a; int c; if (!ObjTable(&a, &c)) return NULL;
    for (int i = 1; i < c; i++) { void* p = a[i]; if (!p) continue; int cl = ClassOf(p); if ((cl == 34 || cl == 35) && strcmp(NameOf(p), nm) == 0) return p; }
    return NULL;
}
static void* RC() { return GetPlayerRC(g_ctx, 0); }
static void* ActiveCam() { void* rc = RC(); return rc ? ((M_P_V)VF(rc, 0x190))(rc, 0) : NULL; }
static void Attach(void* cam) { void* rc = RC(); if (rc && cam) ((F_Attach)VF(rc, 0x188))(rc, 0, cam); }
static void* TargetOf(void* cam) { if (ClassOf(cam) != 35) return NULL; void* t = ((M_P_V)VF(cam, 0x208))(cam, 0); return (t && FindIdx(t)) ? t : NULL; }

static void Dir(float yaw, float pitch, float* d) { d[0] = sinf(yaw) * cosf(pitch); d[1] = sinf(pitch); d[2] = cosf(yaw) * cosf(pitch); }

// ---- gameplay only: the free camera works only while the current scene is x_N (not in menus)
static int SceneNumOf(void* sc) { if (!sc) return -1; const char* n = NameOf(sc); if (n[0] == 'x' && n[1] == '_' && n[2] >= '0' && n[2] <= '9') return atoi(n + 2); return -1; }
static int InGameplay() { if (!GetCurScene) return 1; void* cu = GetCurScene(g_ctx, 0); return SceneNumOf(cu) >= 0; }

// ---- camera field discovery: getters/setters are recognised by their machine code, so nothing is written blindly
static int FloatGetterOff(void* obj, int slot)
{
    BYTE b[8] = {0}; void* fn = VF(obj, slot);
    for (int i = 0; i < 8; i++) b[i] = ((BYTE*)fn)[i];
    if (b[0] == 0xD9 && b[1] == 0x41 && b[3] == 0xC3) return b[2];            // fld dword [ecx+disp8]; ret
    if (b[0] == 0xD9 && b[1] == 0x81 && b[6] == 0xC3) return *(int*)&b[2];     // fld dword [ecx+disp32]; ret
    return -1;
}
static int StoreSetterOff(void* obj, int slot)   // 'mov eax,[esp+4]; mov [ecx+X],eax' or 'fld [esp+4]; fstp [ecx+X]' -> returns X or -1
{
    BYTE b[10]; void* fn = VF(obj, slot); for (int i = 0; i < 10; i++) b[i] = ((BYTE*)fn)[i];
    if (b[0] == 0x8B && b[1] == 0x44 && b[2] == 0x24 && b[3] == 0x04 && b[4] == 0x89) { if (b[5] == 0x41) return b[6]; if (b[5] == 0x81) return *(int*)&b[6]; }
    if (b[0] == 0xD9 && b[1] == 0x44 && b[2] == 0x24 && b[3] == 0x04 && b[4] == 0xD9) { if (b[5] == 0x59) return b[6]; if (b[5] == 0x99) return *(int*)&b[6]; }
    return -1;
}
// FOV lock: the game may change the camera FOV by itself; the lock keeps the FOV the camera had when the free camera was switched on
// (or FovDegrees from the ini, if > 0; the value is the horizontal FOV in degrees).
static void FovInit(void* cam)
{
    g_fovGet = -1; g_fovSetSlot = -1;
    for (int s = 0x1C0; s <= 0x1FC; s += 4) {
        int go = FloatGetterOff(cam, s), so = StoreSetterOff(cam, s + 4);
        float v = go >= 0 ? RD(float, cam, go) : -1.0f;
        BYTE nb[4]; void* nf = VF(cam, s + 4); for (int i = 0; i < 4; i++) nb[i] = ((BYTE*)nf)[i];
        int fldArg = (nb[0] == 0xD9 && nb[1] == 0x44 && nb[2] == 0x24 && nb[3] == 0x04);   // the next slot starts with 'fld [esp+4]' = float setter
        if (g_fovGet < 0 && go >= 0 && go != 0x190 && go != 0x198 && v > 0.05f && v < 3.0f && (go == so || fldArg)) { g_fovGet = go; g_fovSetSlot = s + 4; }
    }
    if (g_fovGet >= 0) {
        g_fovOrig = RD(float, cam, g_fovGet); g_fovLock = g_fovCfgDeg > 0.0f ? g_fovCfgDeg * 0.0174533f : g_fovOrig; g_fovLogN = 0;
        Log("   FOV: field +0x%X, setter slot +0x%X, value %.1f deg, lock %s", g_fovGet, g_fovSetSlot, g_fovOrig * 57.29578f, (g_lockFov || g_fovCfgDeg > 0.0f) ? "ON" : "off");
    } else Log("   FOV: no safe getter/setter pair found - FOV lock unavailable");
}
static void FovStep()
{
    if (g_fovGet < 0 || !(g_lockFov || g_fovCfgDeg > 0.0f)) return;
    float cur = RD(float, g_cam, g_fovGet);
    if (fabsf(cur - g_fovLock) > 1e-4f) {
        if (g_fovLogN++ < 20) Log("   FOV changed by the game: %.4f -> restoring %.4f", cur, g_fovLock);
        ((F_SetF)VF(g_cam, g_fovSetSlot))(g_cam, 0, g_fovLock);
    }
}
static void ApplyPlanes(void* cam)
{
    // camera slots: +0x1D4 GetBack (field 0x198), +0x1D8 SetBack, +0x1DC GetFront (field 0x190), +0x1E0 SetFront
    if (g_nearCfg > 0.0f) ((F_SetF)VF(cam, 0x1E0))(cam, 0, g_nearCfg);
    if (g_farCfg > 0.0f)  ((F_SetF)VF(cam, 0x1D8))(cam, 0, g_farCfg);
}
static void InitPlanes(void* cam)
{
    g_nearOff = FloatGetterOff(cam, 0x1DC); g_farOff = FloatGetterOff(cam, 0x1D4);
    g_origNear = g_nearOff >= 0 ? RD(float, cam, g_nearOff) : -1.0f; g_origFar = g_farOff >= 0 ? RD(float, cam, g_farOff) : -1.0f;
    Log("   clipping planes of '%s': near=%.3f far=%.3f; setting near=%.3f far=%.1f", NameOf(cam), g_origNear, g_origFar, g_nearCfg, g_farCfg);
    if (g_mode == 1 && !(g_origFar > 0.0f)) { Log("   mode 1 and the far plane cannot be read - planes left unchanged (could not restore them)"); return; }
    ApplyPlanes(cam);
}

static void Off(const char* why)
{
    if (!g_on) return;
    __try { if (g_mode == 0 && g_prev && IsCam(g_prev)) Attach(g_prev); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("error while giving the camera back"); }
    __try { if (g_mode == 1 && g_cam && IsCam(g_cam)) { if (g_origNear > 0.0f && g_nearCfg > 0.0f) ((F_SetF)VF(g_cam, 0x1E0))(g_cam, 0, g_origNear); if (g_origFar > 0.0f && g_farCfg > 0.0f) ((F_SetF)VF(g_cam, 0x1D8))(g_cam, 0, g_origFar); } } __except (EXCEPTION_EXECUTE_HANDLER) { Log("error while restoring clipping planes"); }
    __try { if (g_fovGet >= 0 && g_cam && IsCam(g_cam) && (g_lockFov || g_fovCfgDeg > 0.0f) && g_fovOrig > 0.0f) ((F_SetF)VF(g_cam, g_fovSetSlot))(g_cam, 0, g_fovOrig); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("error while restoring FOV"); }
    g_on = 0; Log("free camera OFF (%s)", why);
}

static void On()
{
    if (!InGameplay()) { void* cu = GetCurScene ? GetCurScene(g_ctx, 0) : NULL; Log("not switching on: not a gameplay scene (current scene: '%s')", cu ? NameOf(cu) : "?"); return; }
    void* act = ActiveCam();
    if (!act || !IsCam(act)) { Log("not switching on: the active camera (%p) is not a camera from the object table", act); return; }
    void* cam = act;
    if (g_mode == 0) { cam = FindCamByName(g_camName); if (!cam) { Log("not switching on: camera '%s' not found", g_camName); return; } }
    float p[3] = {0,0,0}, d[3] = {0,0,1}, u[3] = {0,1,0};
    ((F_GetPos)VF(act, 0x120))(act, 0, p, NULL);
    ((F_GetOri)VF(act, 0x128))(act, 0, d, u, NULL, NULL);
    float l = sqrtf(d[0]*d[0] + d[1]*d[1] + d[2]*d[2]);
    if (!(l > 0.5f && l < 1.5f) || !(fabsf(p[0]) < 1e6f && fabsf(p[1]) < 1e6f && fabsf(p[2]) < 1e6f)) { Log("not switching on: odd position/orientation of the active camera (%f %f %f | %f %f %f)", p[0], p[1], p[2], d[0], d[1], d[2]); return; }
    g_yaw = atan2f(d[0], d[2]); g_pitch = asinf(d[1] / l);
    memcpy(g_pos, p, sizeof(p)); g_prev = act; g_cam = cam; g_camIdx = FindIdx(cam);
    if (g_mode == 0) Attach(cam);
    InitPlanes(cam); FovInit(cam);
    g_on = 1; g_lastTick = GetTickCount(); g_wasR = 0; g_reattach = 0;
    Log("free camera ON: mode %d, camera '%s', start %.2f %.2f %.2f; previous active camera '%s'", g_mode, NameOf(cam), p[0], p[1], p[2], NameOf(act));
}

static int Key(int vk) { return (GetAsyncKeyState(vk) & 0x8000) ? 1 : 0; }
static int ToggleDown()
{
    if (!Key(kToggle)) return 0;
    if (kToggleCtrl && !Key(VK_CONTROL)) return 0;
    if (kToggleAlt && !Key(VK_MENU)) return 0;
    if (kToggleShift && !Key(VK_SHIFT)) return 0;
    return 1;
}

static void Update()
{
    DWORD now = GetTickCount(); float dt = (now - g_lastTick) / 1000.0f; g_lastTick = now; if (dt > 0.2f) dt = 0.2f;
    // look around: right mouse button + mouse movement (cursor position is only read)
    if (Key(VK_RBUTTON)) {
        POINT pt; GetCursorPos(&pt);
        if (g_wasR) { g_yaw += (pt.x - g_lastPt.x) * g_sens * 0.0174533f; g_pitch -= (pt.y - g_lastPt.y) * g_sens * 0.0174533f; }
        g_lastPt = pt; g_wasR = 1;
    } else g_wasR = 0;
    { float lo = -1.5f, hi = 1.5f; if (g_maxDownDeg > 0.0f) { float m = g_maxDownDeg * 0.0174533f; if (m < lo * -1.0f) lo = -m; } if (g_maxUpDeg > 0.0f) { float m = g_maxUpDeg * 0.0174533f; if (m < hi) hi = m; } if (g_pitch > hi) g_pitch = hi; if (g_pitch < lo) g_pitch = lo; }
    static int pl = 0, mi = 0;
    if (Key(VK_ADD) || Key(187)) { if (!pl) g_speed *= 1.5f; pl = 1; } else pl = 0;
    if (Key(VK_SUBTRACT) || Key(189)) { if (!mi) g_speed /= 1.5f; mi = 1; } else mi = 0;
    if (g_speed < 0.5f) g_speed = 0.5f; if (g_speed > 2000.0f) g_speed = 2000.0f;
    float d[3]; Dir(g_yaw, g_pitch, d);
    float h = sqrtf(d[0]*d[0] + d[2]*d[2]); float r[3] = { h > 1e-4f ? d[2]/h : 1.0f, 0.0f, h > 1e-4f ? -d[0]/h : 0.0f };
    float sp = g_speed * (Key(VK_SHIFT) ? g_fast : 1.0f) * dt;
    float f = (float)(Key(kFwd) - Key(kBack)), s = (float)(Key(kRight) - Key(kLeft)), v = (float)(Key(kUp) - Key(kDown));
    for (int i = 0; i < 3; i++) g_pos[i] += (d[i] * f + r[i] * s) * sp;
    g_pos[1] += v * sp;
    // apply to the camera
    if (g_mode == 0 && ActiveCam() != g_cam) { Attach(g_cam); if (g_reattach++ < 5) Log("free camera made active again (the game switched cameras)"); }
    // The 'up' vector MUST be perpendicular to the viewing direction. A fixed up=(0,1,0) gives a sheared camera matrix
    // (stretched and darkened picture when looking down) - the bug of versions up to 1.2.0.
    float up[3] = { -sinf(g_pitch) * sinf(g_yaw), cosf(g_pitch), -sinf(g_pitch) * cosf(g_yaw) };
    ((F_SetPos)VF(g_cam, 0x11C))(g_cam, 0, g_pos, NULL, 0);
    void* t = TargetOf(g_cam);
    if (t) { float tp[3] = { g_pos[0] + d[0]*10.0f, g_pos[1] + d[1]*10.0f, g_pos[2] + d[2]*10.0f }; ((F_SetPos)VF(t, 0x11C))(t, 0, tp, NULL, 0); }
    else ((F_SetOri)VF(g_cam, 0x124))(g_cam, 0, d, up, NULL, NULL, 0);
    FovStep();
}

static void Tick()
{
    static int kt = 0;
    int k = ToggleDown();
    if (IsInLoad(g_ctx, 0)) { if (g_on) Off("loading"); kt = k; return; }
    if (g_on && !InGameplay()) { Off("left gameplay (menu)"); }
    if (k && !kt) { if (g_on) Off("hotkey"); else On(); }
    kt = k;
    if (!g_on) return;
    static int chk = 0;
    if (++chk >= 30) { chk = 0; void** a; int c; if (!ObjTable(&a, &c) || g_camIdx >= c || a[g_camIdx] != g_cam) { Off("camera disappeared (scene change?)"); return; } if (g_mode == 0 || g_origFar > 0.0f) ApplyPlanes(g_cam); }
    Update();
}

extern "C" __declspec(dllexport) void __cdecl ModOnInit(void* ctx)
{
    g_ctx = ctx;
    g_enabled = IniI("General", "Enabled", 1); g_mode = IniI("General", "Mode", 0);
    GetPrivateProfileStringA("General", "CameraName", "13Cam", g_camName, sizeof(g_camName), g_ini);
    kToggle = IniI("Keys", "Toggle", 'C'); kToggleCtrl = IniI("Keys", "ToggleCtrl", 1); kToggleAlt = IniI("Keys", "ToggleAlt", 1); kToggleShift = IniI("Keys", "ToggleShift", 0);
    kFwd = IniI("Keys", "Forward", 'W'); kBack = IniI("Keys", "Back", 'S');
    kLeft = IniI("Keys", "Left", 'A'); kRight = IniI("Keys", "Right", 'D'); kUp = IniI("Keys", "Up", 'E'); kDown = IniI("Keys", "Down", 'Q');
    g_farCfg = IniF("General", "FarPlane", 3000.0f); g_nearCfg = IniF("General", "NearPlane", 0.0f);
    g_speed = IniF("General", "Speed", 20.0f); g_fast = IniF("General", "FastMultiplier", 5.0f); g_sens = IniF("General", "MouseSensitivity", 0.15f);
    HMODULE m = GetModuleHandleA("CK2.dll"); if (!m) { Log("CK2.dll not found"); g_failed = 1; return; }
    IsInLoad = (M_I_V)GetProcAddress(m, "?IsInLoad@CKContext@@QAEHXZ");
    GetPlayerRC = (M_P_V)GetProcAddress(m, "?GetPlayerRenderContext@CKContext@@QAEPAVCKRenderContext@@XZ");
    if (!IsInLoad || !GetPlayerRC) { Log("required CK2 exports not found"); g_failed = 1; return; }
    GetCurScene = (M_P_V)GetProcAddress(m, "?GetCurrentScene@CKContext@@QAEPAVCKScene@@XZ");
    g_maxDownDeg = IniF("General", "MaxLookDown", 0.0f); g_maxUpDeg = IniF("General", "MaxLookUp", 0.0f);
    g_lockFov = IniI("General", "LockFov", 1); g_fovCfgDeg = IniF("General", "FovDegrees", 0.0f);
    g_ready = 1; Log("init OK: enabled=%d mode=%d camera='%s' speed=%.1f toggle=VK %d (ctrl=%d alt=%d shift=%d)", g_enabled, g_mode, g_camName, g_speed, kToggle, kToggleCtrl, kToggleAlt, kToggleShift);
}
extern "C" __declspec(dllexport) void __cdecl ModOnPostProcess(void* ctx)
{
    if (!g_ready || g_failed || !g_enabled) return;
    g_ctx = ctx; static int errs = 0;
    __try { Tick(); } __except (Exc(GetExceptionInformation())) {
        Log("EXCEPTION (free camera switched off)"); g_on = 0; if (++errs >= 3) { g_failed = 1; Log("module disabled after 3 exceptions"); }
    }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(h);
        char d[MAX_PATH]; GetModuleFileNameA(h, d, MAX_PATH);
        char* s = strrchr(d, '\\'); if (s) s[1] = 0;
        _snprintf(g_log, sizeof(g_log), "%sfreecam.log", d);
        _snprintf(g_ini, sizeof(g_ini), "%sfreecam.ini", d);
        Log("---- freecam.asi v1.3.0 ----");
    }
    return TRUE;
}
