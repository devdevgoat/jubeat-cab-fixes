/* cabaudio2.c - second sound test program for the jubeat cab's Windows XP.
 *
 * It prints text to its output. Words on the command line select the tests:
 *   mixer    list the volume and mute controls of each sound device
 *   keep     open the default DirectSound device, leave the speaker mode as it is, play a 2-second tone
 *   stereo   the same, but set the speaker mode to "stereo" first
 *   quad     the same, but set the speaker mode to "4 channels" first (the game does this)
 *   buf4     use a 4-channel sound buffer for the tone (default: 2 channels)
 *   primary  also set the format of the main (primary) buffer to the tone's format, as the game does
 *   wp       ask for the exclusive mode (write to the primary buffer); the tone then goes direct to it
 *   front, rear   with buf4: put the tone only on the 2 front or only on the 2 rear channels
 *   sweep    with wp and buf4: 3 s low tone on the front channels, 2 s silence, 3 s high tone on the rear channels
 *   hw       create the primary buffer with the same flags as the game (0x14009)
 *   dev1, dev2, dev3   use the 1st, 2nd, or 3rd DirectSound device, not the default (use with keep)
 * Example: cabaudio2.exe mixer keep
 *
 * WARNING: do not run this program at cab start before the game runs. The words
 * stereo and quad change the speaker mode of the default device, and the game
 * was silent on the headset each time a test program touched that device
 * before the game opened it. Stop the game first, test, then
 * restart the cab.
 *
 * The program uses no C runtime library. Build: see build.bat.
 */
#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#define COBJMACROS
#include <windows.h>
#include <mmsystem.h>
#include <mmreg.h>
#include <ks.h>
#include <ksmedia.h>
#include <dsound.h>

#define RATE 44100

/* The ID of plain sound data (PCM) for multi-channel formats. */
static const GUID pcm_format = {0x00000001, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};

static HANDLE out;
static char line[700];

static void say(void) { DWORD done; WriteFile(out, line, lstrlenA(line), &done, NULL); }

static void zero(void *p, int n) { volatile char *c = (volatile char *)p; while (n--) *c++ = 0; }

static void copy(void *to, const void *from, int n) {
    volatile char *t = (volatile char *)to; const char *f = (const char *)from;
    while (n--) *t++ = *f++;
}

/* Return 1 if the command line has the word. */
static int has(const char *word) {
    const char *c = GetCommandLineA();
    int n = lstrlenA(word), i;
    for (; *c; c++) {
        for (i = 0; i < n && c[i] == word[i]; i++) {}
        if (i == n) return 1;
    }
    return 0;
}

/* Print the controls (volume, mute, and so on) of one mixer line. */
static void show_controls(HMIXEROBJ mixer, MIXERLINEA *ml) {
    static MIXERCONTROLA controls[24];
    MIXERLINECONTROLSA lc;
    MIXERCONTROLDETAILS cd;
    MIXERCONTROLDETAILS_UNSIGNED value[8];
    UINT i;
    if (ml->cControls == 0 || ml->cControls > 24) return;
    zero(&lc, sizeof(lc));
    lc.cbStruct = sizeof(lc); lc.dwLineID = ml->dwLineID; lc.cControls = ml->cControls;
    lc.cbmxctrl = sizeof(MIXERCONTROLA); lc.pamxctrl = controls;
    if (mixerGetLineControlsA(mixer, &lc, MIXER_GETLINECONTROLSF_ALL)) return;
    for (i = 0; i < ml->cControls; i++) {
        zero(&cd, sizeof(cd)); zero(value, sizeof(value));
        cd.cbStruct = sizeof(cd); cd.dwControlID = controls[i].dwControlID; cd.cChannels = 1;
        cd.cbDetails = sizeof(value[0]); cd.paDetails = value;
        if (controls[i].fdwControl & MIXERCONTROL_CONTROLF_MULTIPLE) continue;
        if (mixerGetControlDetailsA(mixer, &cd, MIXER_GETCONTROLDETAILSF_VALUE)) continue;
        wsprintfA(line, "      control \"%s\" type %08lX value %lu (max %lu)\r\n", controls[i].szName,
                  controls[i].dwControlType, value[0].dwValue, controls[i].Bounds.dwMaximum); say();
    }
}

static void mixer_dump(void) {
    UINT n = mixerGetNumDevs(), m, d, s;
    MIXERCAPSA caps;
    MIXERLINEA dest, src;
    HMIXER h;
    for (m = 0; m < n; m++) {
        zero(&caps, sizeof(caps));
        mixerGetDevCapsA(m, &caps, sizeof(caps));
        wsprintfA(line, "mixer %u: \"%s\" lines out/in: %lu\r\n", m, caps.szPname, caps.cDestinations); say();
        if (mixerOpen(&h, m, 0, 0, MIXER_OBJECTF_MIXER)) continue;
        for (d = 0; d < caps.cDestinations; d++) {
            zero(&dest, sizeof(dest)); dest.cbStruct = sizeof(dest); dest.dwDestination = d;
            if (mixerGetLineInfoA((HMIXEROBJ)h, &dest, MIXER_GETLINEINFOF_DESTINATION)) continue;
            wsprintfA(line, "  line \"%s\" type %08lX channels %lu\r\n", dest.szName, dest.dwComponentType, dest.cChannels); say();
            show_controls((HMIXEROBJ)h, &dest);
            for (s = 0; s < dest.cConnections; s++) {
                zero(&src, sizeof(src)); src.cbStruct = sizeof(src); src.dwDestination = d; src.dwSource = s;
                if (mixerGetLineInfoA((HMIXEROBJ)h, &src, MIXER_GETLINEINFOF_SOURCE)) continue;
                wsprintfA(line, "    source \"%s\" type %08lX\r\n", src.szName, src.dwComponentType); say();
                show_controls((HMIXEROBJ)h, &src);
            }
        }
        mixerClose(h);
    }
}

/* The DirectSound devices in list order, for the words dev1, dev2, dev3. */
static GUID devices[8];
static int device_count;

static BOOL CALLBACK remember_device(LPGUID guid, LPCSTR desc, LPCSTR module, LPVOID ctx) {
    (void)module; (void)ctx;
    if (guid && device_count < 8) {
        devices[device_count++] = *guid;
        wsprintfA(line, "  dev%d = \"%s\"\r\n", device_count, desc); say();
    }
    return TRUE;
}

/* Fill the whole looping 4-channel primary buffer with a square tone.
 * "period" is the tone's length in sound frames; it must divide the buffer
 * length, so that the loop has no click. front/rear select the channel pairs. */
static void fill_primary(LPDIRECTSOUNDBUFFER pb, DWORD bytes, int period, int front, int rear) {
    void *p1; DWORD n1; void *p2; DWORD n2;
    short *w;
    DWORD i;
    if (IDirectSoundBuffer_Lock(pb, 0, bytes, &p1, &n1, &p2, &n2, 0)) return;
    w = (short *)p1;
    for (i = 0; i < n1 / 8; i++) {
        short v = (short)(((int)(i % (DWORD)period) < period / 2) ? 5000 : -5000);
        w[4 * i] = w[4 * i + 1] = (short)(front ? v : 0);
        w[4 * i + 2] = w[4 * i + 3] = (short)(rear ? v : 0);
    }
    IDirectSoundBuffer_Unlock(pb, p1, n1, p2, n2);
}

/* Make a small visible window and bring it to the front. The exclusive sound
 * mode is given only to the program whose window has the focus. */
static HWND front_window(void) {
    WNDCLASSA wc;
    HWND w;
    MSG msg;
    int i;
    zero(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "cabaudio2";
    RegisterClassA(&wc);
    w = CreateWindowExA(WS_EX_TOPMOST, "cabaudio2", "cabaudio2", WS_POPUP | WS_VISIBLE, 0, 0, 240, 80, NULL, NULL, wc.hInstance, NULL);
    ShowWindow(w, SW_SHOW);
    SetForegroundWindow(w);
    SetActiveWindow(w);
    SetFocus(w);
    for (i = 0; i < 30; i++) {
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&msg);
        Sleep(10);
    }
    wsprintfA(line, "window %s the foreground window\r\n", GetForegroundWindow() == w ? "is" : "is NOT"); say();
    return w;
}

static void directsound_test(void) {
    static short tone2[RATE * 2 * 2], tone4[RATE * 2 * 4];
    LPDIRECTSOUND8 ds = NULL;
    LPDIRECTSOUNDBUFFER sb = NULL;
    DSBUFFERDESC d;
    WAVEFORMATEXTENSIBLE f;
    DWORD speaker = 0, status = 0, bytes;
    void *p1; DWORD n1; void *p2; DWORD n2;
    void *data;
    HRESULT hr;
    int i, tries, channels = has("buf4") ? 4 : 2, half = RATE / 440;
    GUID *which = NULL;
    HWND window;
    DWORD pos1 = 0, pos2 = 0;

    for (i = 0; i < RATE * 2; i++) {
        short v = (short)(((i / half) & 1) ? 5000 : -5000);
        tone2[2 * i] = tone2[2 * i + 1] = v;
        /* 4 channels: front left, front right, rear left, rear right. */
        tone4[4 * i] = tone4[4 * i + 1] = has("rear") ? 0 : v;
        tone4[4 * i + 2] = tone4[4 * i + 3] = has("front") ? 0 : v;
    }
    data = channels == 4 ? (void *)tone4 : (void *)tone2;
    bytes = (DWORD)(RATE * 2 * channels * 2);

    DirectSoundEnumerateA(remember_device, NULL);
    if (has("dev1") && device_count >= 1) which = &devices[0];
    if (has("dev2") && device_count >= 2) which = &devices[1];
    if (has("dev3") && device_count >= 3) which = &devices[2];
    hr = DirectSoundCreate8(which, &ds, NULL);
    wsprintfA(line, "DirectSoundCreate8(%s): %08lX (0 = OK)\r\n", which ? "selected device" : "default", hr); say();
    if (hr) return;
    window = has("wp") ? front_window() : GetDesktopWindow();
    hr = IDirectSound8_SetCooperativeLevel(ds, window, DSSCL_PRIORITY);
    IDirectSound8_GetSpeakerConfig(ds, &speaker);
    wsprintfA(line, "cooperative level %08lX; speaker mode now %lu (3 = 4 channels, 4 = stereo)\r\n", hr, speaker & 0xFF); say();
    if (has("stereo")) { hr = IDirectSound8_SetSpeakerConfig(ds, DSSPEAKER_STEREO); wsprintfA(line, "set stereo: %08lX\r\n", hr); say(); }
    if (has("quad"))   { hr = IDirectSound8_SetSpeakerConfig(ds, DSSPEAKER_QUAD);   wsprintfA(line, "set 4 channels: %08lX\r\n", hr); say(); }

    zero(&f, sizeof(f));
    f.Format.nChannels = (WORD)channels;
    f.Format.nSamplesPerSec = RATE;
    f.Format.wBitsPerSample = 16;
    f.Format.nBlockAlign = (WORD)(channels * 2);
    f.Format.nAvgBytesPerSec = RATE * f.Format.nBlockAlign;
    if (channels == 4) {
        f.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        f.Format.cbSize = 22;
        f.Samples.wValidBitsPerSample = 16;
        f.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT | SPEAKER_BACK_LEFT | SPEAKER_BACK_RIGHT;
        f.SubFormat = pcm_format;
    } else {
        f.Format.wFormatTag = WAVE_FORMAT_PCM;
    }
    if (has("primary") || has("wp")) {
        LPDIRECTSOUNDBUFFER pb = NULL;
        WAVEFORMATEXTENSIBLE got;
        DSBCAPS bc;
        if (has("wp")) {
            hr = IDirectSound8_SetCooperativeLevel(ds, window, DSSCL_WRITEPRIMARY);
            wsprintfA(line, "exclusive mode: %08lX\r\n", hr); say();
        }
        zero(&d, sizeof(d)); d.dwSize = sizeof(d); d.dwFlags = has("hw") ? 0x14009 : DSBCAPS_PRIMARYBUFFER;
        hr = IDirectSound8_CreateSoundBuffer(ds, &d, &pb, NULL);
        wsprintfA(line, "create primary buffer: %08lX\r\n", hr); say();
        if (hr == 0) {
            hr = IDirectSoundBuffer_SetFormat(pb, &f.Format);
            wsprintfA(line, "set primary format to %d channels: %08lX\r\n", channels, hr); say();
            zero(&got, sizeof(got));
            hr = IDirectSoundBuffer_GetFormat(pb, &got.Format, sizeof(got), NULL);
            wsprintfA(line, "primary format now: %08lX, %u channels, %lu Hz, %u bits\r\n", hr,
                      got.Format.nChannels, got.Format.nSamplesPerSec, got.Format.wBitsPerSample); say();
            if (has("wp")) {
                zero(&bc, sizeof(bc)); bc.dwSize = sizeof(bc);
                IDirectSoundBuffer_GetCaps(pb, &bc);
                if (has("sweep") && channels == 4) {
                    fill_primary(pb, bc.dwBufferBytes, 64, 1, 0);
                    hr = IDirectSoundBuffer_Play(pb, 0, 0, DSBPLAY_LOOPING);
                    wsprintfA(line, "low tone, front channels, 3 s: %08lX\r\n", hr); say();
                    Sleep(3000);
                    fill_primary(pb, bc.dwBufferBytes, 64, 0, 0);
                    Sleep(2000);
                    fill_primary(pb, bc.dwBufferBytes, 32, 0, 1);
                    wsprintfA(line, "high tone, rear channels, 3 s\r\n"); say();
                    Sleep(3000);
                    IDirectSoundBuffer_Stop(pb);
                    IDirectSoundBuffer_Release(pb);
                    IDirectSound8_Release(ds);
                    return;
                }
                hr = IDirectSoundBuffer_Lock(pb, 0, bc.dwBufferBytes, &p1, &n1, &p2, &n2, 0);
                wsprintfA(line, "lock primary (%lu bytes): %08lX\r\n", bc.dwBufferBytes, hr); say();
                if (hr == 0) { copy(p1, data, (int)(n1 < bytes ? n1 : bytes)); IDirectSoundBuffer_Unlock(pb, p1, n1, p2, n2); }
                hr = IDirectSoundBuffer_Play(pb, 0, 0, DSBPLAY_LOOPING);
                wsprintfA(line, "play primary: %08lX\r\n", hr); say();
                Sleep(500);
                IDirectSoundBuffer_GetCurrentPosition(pb, &pos1, NULL);
                Sleep(300);
                IDirectSoundBuffer_GetCurrentPosition(pb, &pos2, NULL);
                IDirectSoundBuffer_GetStatus(pb, &status);
                wsprintfA(line, "status %lu (1 or 5 = it plays), position %lu then %lu\r\n", status, pos1, pos2); say();
                Sleep(1500);
                IDirectSoundBuffer_Stop(pb);
                IDirectSoundBuffer_Release(pb);
                IDirectSound8_Release(ds);
                return;
            }
        }
    }
    zero(&d, sizeof(d));
    d.dwSize = sizeof(d); d.dwFlags = DSBCAPS_GLOBALFOCUS; d.dwBufferBytes = bytes; d.lpwfxFormat = &f.Format;
    hr = IDirectSound8_CreateSoundBuffer(ds, &d, &sb, NULL);
    wsprintfA(line, "create %d-channel buffer: %08lX\r\n", channels, hr); say();
    if (hr == 0) {
        for (tries = 0; tries < 2; tries++) {
            hr = IDirectSoundBuffer_Lock(sb, 0, bytes, &p1, &n1, &p2, &n2, 0);
            if (hr == 0) { copy(p1, data, (int)n1); IDirectSoundBuffer_Unlock(sb, p1, n1, p2, n2); }
            hr = IDirectSoundBuffer_Play(sb, 0, 0, 0);
            wsprintfA(line, "play try %d: %08lX (88780096 = buffer lost)\r\n", tries + 1, hr); say();
            if (hr != DSERR_BUFFERLOST) break;
            hr = IDirectSoundBuffer_Restore(sb);
            wsprintfA(line, "restore: %08lX\r\n", hr); say();
        }
        Sleep(600);
        IDirectSoundBuffer_GetStatus(sb, &status);
        wsprintfA(line, "status after 0.6 s: %lu (1 = it plays)\r\n", status); say();
        Sleep(1700);
        IDirectSoundBuffer_Release(sb);
    }
    IDirectSound8_Release(ds);
}

void entry(void) {
    out = GetStdHandle(STD_OUTPUT_HANDLE);
    CoInitialize(NULL);
    if (has("mixer")) mixer_dump();
    if (has("keep") || has("stereo") || has("quad")) directsound_test();
    wsprintfA(line, "done\r\n"); say();
    ExitProcess(0);
}
