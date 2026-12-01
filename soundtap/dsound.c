/* dsound.c - a helper "dsound.dll" that copies the game's sound to the network.
 *
 * Why: the game plays its sound on 1 device only (for example a USB headset), in an
 * exclusive mode. No other program on the cab can record that sound. But the game gives
 * each block of sound to Windows through "dsound.dll". Windows looks for that file in the
 * game's own folder first. So this file takes the place of the Windows file, gives each
 * call to the real Windows file unchanged, and also sends a copy of each sound block to
 * a PC on the network (UDP).
 *
 * Where it goes on the cab:   D:\L44\J\mstrpro\contents\modules\dsound.dll
 * How to turn the copy on:    make the text file D:\cabfix\sound-to.txt with 1 line:
 *                                 10.0.0.208 9000
 *                             (address and port of the PC that listens)
 * How to turn the copy off:   delete D:\cabfix\sound-to.txt. Then this file only passes
 *                             the calls on. To remove the helper fully, delete dsound.dll.
 * Test record:                D:\cabfix\dsound-log.txt (the first calls only, so it stays small)
 *
 * What it sends: packets of 12 bytes of header and then raw sound (16-bit samples):
 *     bytes 0-3   packet number (counts up from 0)
 *     bytes 4-7   samples each second (for example 48000)
 *     bytes 8-9   channels (for example 4)
 *     bytes 10-11 bits for each sample (16)
 *
 * The game uses only 1 function of dsound.dll: DirectSoundCreate8 (number 11).
 * Build: see build.bat. The program uses no C runtime, so it runs on Windows XP.
 */
#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#define COBJMACROS
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <dsound.h>

#define SWITCH_FILE "D:\\cabfix\\sound-to.txt"
#define LOG_FILE    "D:\\cabfix\\dsound-log.txt"
#define MAX_LOG_LINES 120
#define PACKET_SOUND_BYTES 1280          /* a multiple of 8, so that 4 channels stay whole */

/* ---- small tools (no C runtime) ---- */

static int logLines = 0;
static void logLine(const char *text)
{
    HANDLE f; DWORD done; int n = 0;
    if (logLines++ >= MAX_LOG_LINES) return;
    f = CreateFileA(LOG_FILE, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    while (text[n]) n++;
    WriteFile(f, text, n, &done, NULL);
    WriteFile(f, "\r\n", 2, &done, NULL);
    CloseHandle(f);
}

static int sameGuid(const GUID *a, const GUID *b)
{
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
    int i;
    for (i = 0; i < 16; i++) if (x[i] != y[i]) return 0;
    return 1;
}

static const GUID idUnknown = {0x00000000, 0x0000, 0x0000, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID idSound   = {0x279AFA83, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
static const GUID idSound8  = {0xC50A7E93, 0xF395, 0x4834, {0x9E, 0xF6, 0x7F, 0xA9, 0x9D, 0xE5, 0x09, 0x66}};
static const GUID idBuffer  = {0x279AFA85, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};

/* ---- the network copy ---- */

static SOCKET sock = INVALID_SOCKET;
static struct sockaddr_in target;
static int copyOn = 0;                    /* 1 when the switch file gave a good address */
static struct { DWORD number, rate; WORD channels, bits; } header;

/* Read "address port" from the switch file. Without the file, the copy stays off. */
static void readSwitchFile(void)
{
    char text[64]; DWORD got = 0; int i = 0; unsigned port = 0; WSADATA wsa;
    HANDLE f = CreateFileA(SWITCH_FILE, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) { logLine("no switch file: pass the calls on only"); return; }
    ReadFile(f, text, sizeof(text) - 1, &got, NULL);
    CloseHandle(f);
    text[got] = 0;
    while (text[i] && text[i] != ' ') i++;
    if (!text[i]) { logLine("switch file: no port"); return; }
    text[i++] = 0;
    while (text[i] >= '0' && text[i] <= '9') port = port * 10 + (text[i++] - '0');
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) { logLine("no network"); return; }
    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    target.sin_family = AF_INET;
    target.sin_addr.s_addr = inet_addr(text);
    target.sin_port = htons((u_short)port);
    if (sock == INVALID_SOCKET || target.sin_addr.s_addr == INADDR_NONE || port == 0) { logLine("switch file: bad address"); return; }
    copyOn = 1;
    logLine("copy on");
}

/* Send one piece of sound, in packets. */
static void sendSound(const char *data, DWORD bytes)
{
    WSABUF parts[2]; DWORD sent;
    while (bytes > 0) {
        DWORD n = bytes > PACKET_SOUND_BYTES ? PACKET_SOUND_BYTES : bytes;
        parts[0].buf = (char *)&header; parts[0].len = 12;
        parts[1].buf = (char *)data;    parts[1].len = n;
        WSASendTo(sock, parts, 2, &sent, 0, (struct sockaddr *)&target, sizeof(target), NULL, NULL);
        header.number++;
        data += n; bytes -= n;
    }
}

/* ---- the stand-in for the game's main sound buffer ---- */

typedef struct {
    IDirectSoundBufferVtbl *lpVtbl;       /* must be first: the game calls through this table */
    IDirectSoundBuffer *real;
    int calls;
} Buffer;
#define REAL(p) (((Buffer *)(p))->real)

static HRESULT WINAPI bQuery(IDirectSoundBuffer *p, REFIID id, void **out)
{
    if (sameGuid(id, &idUnknown) || sameGuid(id, &idBuffer)) { *out = p; IDirectSoundBuffer_AddRef(REAL(p)); return S_OK; }
    return IDirectSoundBuffer_QueryInterface(REAL(p), id, out);
}
static ULONG WINAPI bAddRef(IDirectSoundBuffer *p) { return IDirectSoundBuffer_AddRef(REAL(p)); }
static ULONG WINAPI bRelease(IDirectSoundBuffer *p)
{
    ULONG left = IDirectSoundBuffer_Release(REAL(p));
    if (left == 0) HeapFree(GetProcessHeap(), 0, p);
    return left;
}
static HRESULT WINAPI bGetCaps(IDirectSoundBuffer *p, LPDSBCAPS a) { return IDirectSoundBuffer_GetCaps(REAL(p), a); }
static HRESULT WINAPI bGetPos(IDirectSoundBuffer *p, LPDWORD a, LPDWORD b) { return IDirectSoundBuffer_GetCurrentPosition(REAL(p), a, b); }
static HRESULT WINAPI bGetFormat(IDirectSoundBuffer *p, LPWAVEFORMATEX a, DWORD b, LPDWORD c) { return IDirectSoundBuffer_GetFormat(REAL(p), a, b, c); }
static HRESULT WINAPI bGetVolume(IDirectSoundBuffer *p, LPLONG a) { return IDirectSoundBuffer_GetVolume(REAL(p), a); }
static HRESULT WINAPI bGetPan(IDirectSoundBuffer *p, LPLONG a) { return IDirectSoundBuffer_GetPan(REAL(p), a); }
static HRESULT WINAPI bGetFreq(IDirectSoundBuffer *p, LPDWORD a) { return IDirectSoundBuffer_GetFrequency(REAL(p), a); }
static HRESULT WINAPI bGetStatus(IDirectSoundBuffer *p, LPDWORD a) { return IDirectSoundBuffer_GetStatus(REAL(p), a); }
static HRESULT WINAPI bInit(IDirectSoundBuffer *p, LPDIRECTSOUND a, LPCDSBUFFERDESC b) { return IDirectSoundBuffer_Initialize(REAL(p), a, b); }
static HRESULT WINAPI bLock(IDirectSoundBuffer *p, DWORD at, DWORD bytes, LPVOID *p1, LPDWORD n1, LPVOID *p2, LPDWORD n2, DWORD flags)
{
    return IDirectSoundBuffer_Lock(REAL(p), at, bytes, p1, n1, p2, n2, flags);
}
static HRESULT WINAPI bPlay(IDirectSoundBuffer *p, DWORD a, DWORD b, DWORD c) { return IDirectSoundBuffer_Play(REAL(p), a, b, c); }
static HRESULT WINAPI bSetPos(IDirectSoundBuffer *p, DWORD a) { return IDirectSoundBuffer_SetCurrentPosition(REAL(p), a); }
static HRESULT WINAPI bSetFormat(IDirectSoundBuffer *p, LPCWAVEFORMATEX a) { return IDirectSoundBuffer_SetFormat(REAL(p), a); }
static HRESULT WINAPI bSetVolume(IDirectSoundBuffer *p, LONG a) { return IDirectSoundBuffer_SetVolume(REAL(p), a); }
static HRESULT WINAPI bSetPan(IDirectSoundBuffer *p, LONG a) { return IDirectSoundBuffer_SetPan(REAL(p), a); }
static HRESULT WINAPI bSetFreq(IDirectSoundBuffer *p, DWORD a) { return IDirectSoundBuffer_SetFrequency(REAL(p), a); }
static HRESULT WINAPI bStop(IDirectSoundBuffer *p) { return IDirectSoundBuffer_Stop(REAL(p)); }

/* The game calls Unlock after it wrote a block of sound. This is where the copy goes out. */
static HRESULT WINAPI bUnlock(IDirectSoundBuffer *p, LPVOID p1, DWORD n1, LPVOID p2, DWORD n2)
{
    Buffer *me = (Buffer *)p;
    char line[120];
    if (me->calls == 0) {                 /* first block: ask Windows for the sound format */
        char format[64]; WAVEFORMATEX *w = (WAVEFORMATEX *)format;
        w->nSamplesPerSec = 48000; w->nChannels = 4; w->wBitsPerSample = 16;
        IDirectSoundBuffer_GetFormat(me->real, w, sizeof(format), NULL);
        header.number = 0; header.rate = w->nSamplesPerSec; header.channels = w->nChannels; header.bits = w->wBitsPerSample;
        wsprintfA(line, "format: %lu samples/s, %u channels, %u bits", header.rate, header.channels, header.bits);
        logLine(line);
    }
    if (me->calls < 30) {
        wsprintfA(line, "unlock %d: %lu + %lu bytes at tick %lu", me->calls, n1, n2, GetTickCount());
        logLine(line);
    }
    me->calls++;
    if (p1 && n1) sendSound((const char *)p1, n1);
    if (p2 && n2) sendSound((const char *)p2, n2);
    return IDirectSoundBuffer_Unlock(me->real, p1, n1, p2, n2);
}
static HRESULT WINAPI bRestore(IDirectSoundBuffer *p) { return IDirectSoundBuffer_Restore(REAL(p)); }

static IDirectSoundBufferVtbl bufferTable = {
    bQuery, bAddRef, bRelease, bGetCaps, bGetPos, bGetFormat, bGetVolume, bGetPan, bGetFreq, bGetStatus,
    bInit, bLock, bPlay, bSetPos, bSetFormat, bSetVolume, bSetPan, bSetFreq, bStop, bUnlock, bRestore
};

/* ---- the stand-in for the sound device object ---- */

typedef struct {
    IDirectSound8Vtbl *lpVtbl;
    IDirectSound8 *real;
} Device;
#define DEV(p) (((Device *)(p))->real)

static HRESULT WINAPI dQuery(IDirectSound8 *p, REFIID id, void **out)
{
    if (sameGuid(id, &idUnknown) || sameGuid(id, &idSound) || sameGuid(id, &idSound8)) { *out = p; IDirectSound8_AddRef(DEV(p)); return S_OK; }
    return IDirectSound8_QueryInterface(DEV(p), id, out);
}
static ULONG WINAPI dAddRef(IDirectSound8 *p) { return IDirectSound8_AddRef(DEV(p)); }
static ULONG WINAPI dRelease(IDirectSound8 *p)
{
    ULONG left = IDirectSound8_Release(DEV(p));
    if (left == 0) HeapFree(GetProcessHeap(), 0, p);
    return left;
}

/* The game makes its sound buffers here. Only the main ("primary") buffer gets a stand-in,
   because the game writes all its sound into that one. */
static HRESULT WINAPI dCreateBuffer(IDirectSound8 *p, LPCDSBUFFERDESC desc, LPDIRECTSOUNDBUFFER *out, LPUNKNOWN outer)
{
    char line[100]; Buffer *b;
    HRESULT r = IDirectSound8_CreateSoundBuffer(DEV(p), desc, out, outer);
    wsprintfA(line, "CreateSoundBuffer flags %08lX bytes %lu result %08lX", desc ? desc->dwFlags : 0, desc ? desc->dwBufferBytes : 0, r);
    logLine(line);
    if (FAILED(r) || !desc || !(desc->dwFlags & DSBCAPS_PRIMARYBUFFER)) return r;
    b = (Buffer *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Buffer));
    if (!b) return r;                     /* no memory: the game still gets the real buffer */
    b->lpVtbl = &bufferTable;
    b->real = *out;
    *out = (IDirectSoundBuffer *)b;
    return r;
}
static HRESULT WINAPI dGetCaps(IDirectSound8 *p, LPDSCAPS a) { return IDirectSound8_GetCaps(DEV(p), a); }
static HRESULT WINAPI dDuplicate(IDirectSound8 *p, LPDIRECTSOUNDBUFFER a, LPDIRECTSOUNDBUFFER *b)
{
    if (a && a->lpVtbl == &bufferTable) a = REAL(a);     /* give Windows the real buffer, not the stand-in */
    return IDirectSound8_DuplicateSoundBuffer(DEV(p), a, b);
}
static HRESULT WINAPI dSetLevel(IDirectSound8 *p, HWND a, DWORD b)
{
    char line[60];
    wsprintfA(line, "SetCooperativeLevel %lu", b);
    logLine(line);
    return IDirectSound8_SetCooperativeLevel(DEV(p), a, b);
}
static HRESULT WINAPI dCompact(IDirectSound8 *p) { return IDirectSound8_Compact(DEV(p)); }
static HRESULT WINAPI dGetSpeaker(IDirectSound8 *p, LPDWORD a) { return IDirectSound8_GetSpeakerConfig(DEV(p), a); }
static HRESULT WINAPI dSetSpeaker(IDirectSound8 *p, DWORD a) { return IDirectSound8_SetSpeakerConfig(DEV(p), a); }
static HRESULT WINAPI dInit(IDirectSound8 *p, LPCGUID a) { return IDirectSound8_Initialize(DEV(p), a); }
static HRESULT WINAPI dVerify(IDirectSound8 *p, LPDWORD a) { return IDirectSound8_VerifyCertification(DEV(p), a); }

static IDirectSound8Vtbl deviceTable = {
    dQuery, dAddRef, dRelease, dCreateBuffer, dGetCaps, dDuplicate, dSetLevel, dCompact,
    dGetSpeaker, dSetSpeaker, dInit, dVerify
};

/* ---- the 1 function that the game uses ---- */

typedef HRESULT (WINAPI *CreateFunction)(LPCGUID, LPDIRECTSOUND8 *, LPUNKNOWN);

HRESULT WINAPI TapDirectSoundCreate8(LPCGUID device, LPDIRECTSOUND8 *out, LPUNKNOWN outer)
{
    char path[MAX_PATH + 20]; int n; HMODULE real; CreateFunction create; HRESULT r; Device *d;
    n = GetSystemDirectoryA(path, MAX_PATH);
    lstrcpyA(path + n, "\\dsound.dll");
    real = LoadLibraryA(path);            /* the real file of Windows */
    create = real ? (CreateFunction)GetProcAddress(real, "DirectSoundCreate8") : NULL;
    if (!create) { logLine("the real dsound.dll did not load"); return DSERR_NODRIVER; }
    r = create(device, out, outer);
    logLine(SUCCEEDED(r) ? "DirectSoundCreate8 ok" : "DirectSoundCreate8 failed");
    if (FAILED(r)) return r;
    readSwitchFile();
    if (!copyOn) return r;                /* copy off: the game gets the real object, untouched */
    d = (Device *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Device));
    if (!d) return r;
    d->lpVtbl = &deviceTable;
    d->real = *out;
    *out = (IDirectSound8 *)d;
    return r;
}

BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID reserved)
{
    (void)dll; (void)reason; (void)reserved;
    return TRUE;
}
