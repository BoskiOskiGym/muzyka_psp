#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspaudio.h>
#include <pspaudiolib.h>
#include <math.h>
#include <stdlib.h>

PSP_MODULE_INFO("PSP_Synth_Starter", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define SAMPLE_RATE 44100
#define PI 3.14159265f

// Zmienne stanu dla naszych 4 syntezowanych dźwięków
float kick_env = 0.0f, kick_phase = 0.0f;
float snare_env = 0.0f;
float hihat_env = 0.0f;
float bass_env = 0.0f, bass_phase = 0.0f;

// Funkcja wywoływana automatycznie przez sprzęt PSP, gdy potrzebuje nowej porcji dźwięku
void audioCallback(void* buf, unsigned int length, void *userdata) {
    short* samples = (short*)buf;

    for (unsigned int i = 0; i < length; i++) {
        float mix = 0.0f;

        // 1. KICK (Stopa - sinusoida spadająca od 150Hz do 40Hz)
        if (kick_env > 0.001f) {
            float freq = 40.0f + (110.0f * kick_env);
            kick_phase += (2.0f * PI * freq) / SAMPLE_RATE;
            mix += sinf(kick_phase) * kick_env * 0.8f;
            kick_env *= 0.9992f; // Czas zanikania
        }

        // 2. SNARE (Werbel - szum biały)
        if (snare_env > 0.001f) {
            float noise = ((float)(rand() % 2000) / 1000.0f) - 1.0f;
            mix += noise * snare_env * 0.6f;
            snare_env *= 0.9990f;
        }

        // 3. HI-HAT (Krótki szum)
        if (hihat_env > 0.001f) {
            float noise = ((float)(rand() % 2000) / 1000.0f) - 1.0f;
            mix += noise * hihat_env * 0.4f;
            hihat_env *= 0.9970f;
        }

        // 4. BASS (Fala prostokątna 110Hz - dźwięk A2)
        if (bass_env > 0.001f) {
            bass_phase += (2.0f * PI * 110.0f) / SAMPLE_RATE;
            if (bass_phase > 2.0f * PI) bass_phase -= 2.0f * PI;
            float square = (bass_phase < PI) ? 1.0f : -1.0f;
            mix += square * bass_env * 0.3f;
            bass_env *= 0.9995f;
        }

        // Zabezpieczenie przed przesterowaniem (clipping)
        if (mix > 1.0f) mix = 1.0f;
        if (mix < -1.0f) mix = -1.0f;

        // Zapis do bufora stereo (kanał lewy i prawy)
        short final_sample = (short)(mix * 32767.0f);
        samples[i * 2]     = final_sample; // Lewy
        samples[i * 2 + 1] = final_sample; // Prawy
    }
}

// Standardowy kod wyjścia z aplikacji na PSP (przycisk HOME)
int exit_callback(int arg1, int arg2, void *common) {
    sceKernelExitGame();
    return 0;
}
int CallbackThread(SceSize args, void *argp) {
    int cbid = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}
void SetupCallbacks(void) {
    int thid = sceKernelCreateThread("update_thread", CallbackThread, 0x11, 0xFA0, 0, 0);
    if (thid >= 0) sceKernelStartThread(thid, 0, 0);
}

int main() {
    SetupCallbacks();
    pspDebugScreenInit();

    // Inicjalizacja audio i przypisanie naszego miksera do kanału 0
    pspAudioInit();
    pspAudioSetChannelCallback(0, audioCallback, NULL);

    SceCtrlData pad;
    unsigned int old_buttons = 0;

    pspDebugScreenPrintf("=== PSP MINI SYNTH & DRUMS ===\n\n");
    pspDebugScreenPrintf("[X]  - Kick (Stopa)\n");
    pspDebugScreenPrintf("[O]  - Snare (Werbel)\n");
    pspDebugScreenPrintf("[[]] - Hi-Hat\n");
    pspDebugScreenPrintf("[/\\] - Bass\n\n");
    pspDebugScreenPrintf("[START] - Wyjscie\n");

    while (1) {
        sceCtrlReadBufferPositive(&pad, 1);
        
        // Wykrywanie tylko momentu wciśnięcia przycisku (zbocze narastające)
        unsigned int pressed = pad.Buttons & ~old_buttons;
        old_buttons = pad.Buttons;

        if (pressed & PSP_CTRL_CROSS)    { kick_env = 1.0f; kick_phase = 0.0f; }
        if (pressed & PSP_CTRL_CIRCLE)   { snare_env = 1.0f; }
        if (pressed & PSP_CTRL_SQUARE)   { hihat_env = 1.0f; }
        if (pressed & PSP_CTRL_TRIANGLE) { bass_env = 1.0f; bass_phase = 0.0f; }
        
        if (pressed & PSP_CTRL_START) break;

        sceKernelDelayThread(10000); // Mała pauza, żeby nie obciążać CPU w 100%
    }

    pspAudioEnd();
    sceKernelExitGame();
    return 0;
}
