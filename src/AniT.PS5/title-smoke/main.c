#include <stdint.h>

extern int sceUserServiceInitialize(void *parameters);
extern int sceUserServiceGetInitialUser(int *user_id);
extern int scePadInit(void);
extern int scePadOpen(int user_id, int type, int index, void *parameters);
extern int scePadReadState(int handle, void *state);
extern int scePadClose(int handle);
extern int sceKernelSendNotificationRequest(int device, void *request, int size, int flags);
extern int sceKernelUsleep(unsigned int microseconds);
extern int sceSystemServiceLoadExec(const char *path, const char **arguments);

enum {
    PAD_CIRCLE = 0x2000,
    PAD_CROSS = 0x4000
};

static void notify(const char *message)
{
    unsigned char request[3120];
    volatile unsigned char *bytes = request;
    for (unsigned int i = 0; i < sizeof request; ++i) {
        bytes[i] = 0;
    }
    for (unsigned int i = 0; message[i] && i < sizeof request - 46; ++i) {
        request[45 + i] = (unsigned char)message[i];
    }
    sceKernelSendNotificationRequest(0, request, sizeof request, 0);
}

/* The title CRT calls this hook before its generic libc exit. */
_Noreturn void catchReturnFromMain(int status)
{
    (void)status;
    sceSystemServiceLoadExec("exit", 0);
    notify("AniT: feche o teste pelo botao PS.");
    for (;;) {
        sceKernelUsleep(100000);
    }
}

int main(void)
{
    notify("AniT: aplicativo iniciado.");
    int user_id;
    sceUserServiceInitialize(0);
    if (sceUserServiceGetInitialUser(&user_id) < 0 || scePadInit() < 0) {
        notify("AniT: falha ao inicializar o DualSense.");
        return 1;
    }
    const int pad = scePadOpen(user_id, 0, 0, 0);
    if (pad < 0) {
        notify("AniT: controle indisponivel.");
        return 1;
    }

    notify("AniT: pressione X para confirmar ou Circulo para sair.");
    uint32_t previous = 0;
    for (int frame = 0; frame < 625; ++frame) {
        uint32_t state[256];
        if (scePadReadState(pad, state) >= 0 && !(state[0] & UINT32_C(0x80000000))) {
            const uint32_t pressed = state[0] & ~previous;
            if (pressed & PAD_CIRCLE) {
                break;
            }
            if (pressed & PAD_CROSS) {
                notify("AniT: DualSense confirmado.");
                break;
            }
            previous = state[0];
        }
        sceKernelUsleep(16000);
    }
    scePadClose(pad);
    return 0;
}
