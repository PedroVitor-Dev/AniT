#include <stdint.h>
#include <stddef.h>
#include "movie.h"
#include "bridge.h"
#include "receive.h"

typedef struct SDL_Window SDL_Window;
int anit_display_open(SDL_Window **window);
int anit_display_draw(SDL_Window *window, int selected, unsigned glow);
int anit_display_receive(SDL_Window *, const char *, const char *, int, unsigned);
void anit_display_close(SDL_Window *window);
const char *anit_display_error(void);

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
    PAD_L1 = 0x400, PAD_R1 = 0x800, PAD_TRIANGLE = 0x1000,
    PAD_UP = 0x10, PAD_RIGHT = 0x20, PAD_DOWN = 0x40,
    PAD_LEFT = 0x80,
    PAD_CIRCLE = 0x2000, PAD_SQUARE = 0x8000,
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

extern uint64_t sceKernelGetProcessTime(void);
int anit_display_frame(SDL_Window *window, const MovieFrame *frame);

static const char *open_choice(int choice, const char **source)
{
    *source = NULL;
    if (choice == 0) return movie_open(NULL);
    if (choice == 3) return movie_open("/app0/demo.mp4");
    if (choice == 2) {
        *source = "/data/AniT/episodio.mp4";
        const char *error = movie_open(*source);
        if (error != movie_unavailable) return error;
        *source = NULL;
        error = movie_open("/app0/episodio.mp4");
        if (error == movie_unavailable) return "Coloque episodio.mp4 junto de eboot.bin.";
        return error;
    }
    static char path[] = "/mnt/usb0/AniT/episodio.mp4";
    *source = path;
    for (char port = '0'; port <= '3'; ++port) {
        path[8] = port;
        const char *error = movie_open(path);
        if (!error || error != movie_unavailable) return error;
    }
    return "USB: procure AniT/episodio.mp4 no pendrive.";
}

extern const char *resume_open(int user_id, const char *source);
extern int resume_save(void);
extern void resume_finished(void);

static void checkpoint(int *warned)
{
    int saved = bridge_is_linked() ? bridge_checkpoint(movie_position(), 0) : resume_save();
    if (!saved && !*warned) {
        notify("AniT: nao foi possivel salvar o progresso local.");
        *warned = 1;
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

    SDL_Window *window = 0;
    if (anit_display_open(&window) < 0) {
        notify(anit_display_error());
        scePadClose(pad);
        return 1;
    }
    int choice = 0, playing = 0, paused = 0, dirty = 1;
    int preview = 0, warned = 0, receiving = 0;
    unsigned shown = 0;
    uint64_t next_save = 0;
    uint64_t deadline = 0;
    uint64_t glow_start = sceKernelGetProcessTime();
    unsigned previous_glow = 0;
    uint32_t previous = 0;
    for (;;) {
        if (!playing && !receiving) {
            const uint64_t elapsed = sceKernelGetProcessTime() - glow_start;
            const unsigned glow = elapsed < 540000 ? 6 - (unsigned)(elapsed / 90000) : 0;
            if ((dirty || glow != previous_glow) && anit_display_draw(window, choice, glow) < 0) {
                notify(anit_display_error());
                break;
            }
            previous_glow = glow;
        }
        dirty = 0;
        uint32_t state[256];
        uint32_t pressed = 0;
        if (scePadReadState(pad, state) >= 0 && !(state[0] & UINT32_C(0x80000000))) {
            pressed = state[0] & ~previous;
            previous = state[0];
        }
        if (receiving) {
            if (pressed & PAD_CIRCLE) {
                receive_stop();
                receiving = 0;
                dirty = 1;
            } else {
                receive_tick(sceKernelGetProcessTime());
                unsigned completed = receive_revision();
                if (completed != shown) {
                    shown = completed;
                    if (anit_display_receive(window, receive_address(), receive_pin(), receive_to_usb(), shown) < 0) {
                        notify(anit_display_error());
                        break;
                    }
                }
                sceKernelUsleep(2000);
            }
            continue;
        }
        if (!playing && (pressed & PAD_SQUARE)) {
            const char *error = receive_start();
            if (error) notify(error);
            else if (anit_display_receive(window, receive_address(), receive_pin(), receive_to_usb(), 0) < 0) {
                notify(anit_display_error());
                break;
            } else {
                receiving = 1;
                shown = 0;
                notify("AniT: abra o endereco da TV no navegador do PC.");
            }
            continue;
        }
        if (pressed & PAD_CIRCLE) {
            if (!playing) break;
            if (choice != 3) checkpoint(&warned);
            movie_close();
            playing = 0;
            dirty = 1;
            continue;
        }
        if (!playing && !receiving) {
            int next = choice;
            if (pressed & PAD_LEFT) next &= ~1;
            if (pressed & PAD_RIGHT) next |= 1;
            if (pressed & PAD_UP) next &= ~2;
            if (pressed & PAD_DOWN) next |= 2;
            if (next != choice) {
                choice = next;
                glow_start = sceKernelGetProcessTime();
                dirty = 1;
            }
        }
        if (pressed & PAD_CROSS) {
            if (playing) {
                paused = !paused;
                if (paused && choice != 3) checkpoint(&warned);
                if (paused) notify("AniT: pausado. X para continuar.");
            } else {
                const char *source;
                const char *error = open_choice(choice, &source);
                if (!error && choice != 3) error = resume_open(user_id, source);
                warned = 0;
                next_save = sceKernelGetProcessTime() + 10000000;
                if (error) { notify(error); movie_close(); }
                else { playing = 1; paused = preview = 0; dirty = 0; }
            }
            deadline = sceKernelGetProcessTime();
        }
        if (playing && (pressed & (PAD_L1 | PAD_R1 | PAD_TRIANGLE | PAD_LEFT | PAD_RIGHT))) {
            int seconds = (pressed & PAD_TRIANGLE) ? 85 : (pressed & PAD_L1) ? -10 :
                          (pressed & PAD_R1) ? 10 : (pressed & PAD_LEFT) ? -5 : 5;
            const char *error = movie_seek(seconds);
            if (error) {
                notify(error);
                movie_close();
                playing = preview = 0;
                dirty = 1;
                continue;
            }
            preview = 1;
            deadline = sceKernelGetProcessTime();
        }
        if (playing && (!paused || preview) && sceKernelGetProcessTime() >= deadline) {
            int done;
            MovieFrame frame;
            const char *error = movie_next(&frame, &done);
            if (!error && frame.pixels) {
                if (choice != 3 && sceKernelGetProcessTime() >= next_save) {
                    checkpoint(&warned);
                    next_save = sceKernelGetProcessTime() + 10000000;
                }
                if (preview) deadline = sceKernelGetProcessTime();
                preview = 0;
                if (anit_display_frame(window, &frame) < 0) error = anit_display_error();
                deadline += (uint64_t)frame.duration_ms * 1000;
            }
            if (error || done) {
                if (error) notify(error);
                else if (done && choice != 3) {
                    if (!bridge_checkpoint(movie_position(), 1)) notify("AniT: falha ao salvar conclusao.");
                    resume_finished();
                }
                movie_close();
                playing = 0;
                dirty = 1;
            }
        }
        sceKernelUsleep(playing && (!paused || preview) ? 1000 : 12000);
    }
    movie_close();
    receive_stop();
    anit_display_close(window);
    scePadClose(pad);
    return 0;
}
