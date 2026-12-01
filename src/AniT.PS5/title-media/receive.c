#ifdef _WIN32
#define _CRT_RAND_S
#endif
#include "receive.h"
#include "bridge.h"
#include "movie.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <fcntl.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <io.h>
#include <direct.h>
#include <windows.h>
typedef SOCKET Socket;
#define BAD INVALID_SOCKET
#define close_socket closesocket
#define file_open _open
#define file_close _close
#define file_write _write
#define file_remove _unlink
#define file_sync _commit
#define make_folder(path) _mkdir(path)
#define binary_mode _O_BINARY
#define read_flags 0
#define write_flags 0
#define WOULD_BLOCK (WSAGetLastError() == WSAEWOULDBLOCK)
static int replace_file(const char *from, const char *to)
{
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING) ? 0 : -1;
}
#else
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
typedef int Socket;
#define BAD (-1)
#define close_socket close
#define read_flags MSG_DONTWAIT
#define write_flags (MSG_DONTWAIT | MSG_NOSIGNAL)
#define WOULD_BLOCK (errno == EAGAIN || errno == EWOULDBLOCK)
#define binary_mode 0
extern int sceKernelOpen(const char *, int, int);
extern int sceKernelClose(int);
extern int64_t sceKernelWrite(int, const void *, size_t);
extern int sceKernelFsync(int);
extern int sceKernelUnlink(const char *);
extern int sceKernelMkdir(const char *, int);
extern int sceKernelRename(const char *, const char *);
extern int sceRandomGetRandomNumber(void *, size_t);
#define file_open sceKernelOpen
#define file_close sceKernelClose
#define file_write sceKernelWrite
#define file_sync sceKernelFsync
#define file_remove sceKernelUnlink
#define make_folder(path) sceKernelMkdir(path, 0755)
#define replace_file sceKernelRename
#endif

extern const char anit_receive_page[];
enum { PORT = 7070, HEADER_LIMIT = 8192 };
static Socket listener = BAD, client = BAD;
static int output = -1;
static unsigned revision, failures, destination_usb;
static uint64_t activity, remaining;
static char address[32], pin[7], destination[80], temp[96];
static char request[HEADER_LIMIT + 1], response[400];
static size_t used, sent, response_bytes, body_bytes;
static const char *body;
static unsigned char prefix[8];
static size_t prefix_used;
static char episode[33], profile[33], progress_reply[128];
static uint64_t start_position;

const char *receive_address(void) { return address; }
const char *receive_pin(void) { return pin; }
int receive_to_usb(void) { return destination_usb != 0; }
unsigned receive_revision(void) { return revision; }

static void drop(void)
{
    if (client != BAD) close_socket(client);
    client = BAD;
    if (output >= 0) {
        file_close(output);
        file_remove(temp);
    }
    output = -1;
    remaining = used = sent = response_bytes = body_bytes = prefix_used = start_position = 0;
    episode[0] = profile[0] = 0;
}

void receive_stop(void)
{
    drop();
    if (listener != BAD) close_socket(listener);
    listener = BAD;
}

static struct sockaddr_in endpoint(unsigned long ip, unsigned port)
{
    struct sockaddr_in addr = {0};
#ifndef _WIN32
    addr.sin_len = sizeof addr;
#endif
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = ip;
    addr.sin_port = htons(port);
    return addr;
}

static int find_destination(const char *folder)
{
    make_folder(folder);
    snprintf(destination, sizeof destination, "%s/episodio.mp4", folder);
    snprintf(temp, sizeof temp, "%s/.receber-%s.tmp", folder, pin);
    int probe = file_open(temp, O_WRONLY | O_CREAT | O_EXCL | binary_mode, 0600);
    if (probe < 0) return 0;
    file_close(probe);
    return file_remove(temp) == 0;
}

const char *receive_start(void)
{
    receive_stop();
    unsigned random;
#ifdef _WIN32
    if (rand_s(&random)) return "AniT: falha ao gerar PIN.";
    struct sockaddr_in local = endpoint(htonl(INADDR_LOOPBACK), PORT);
#else
    if (sceRandomGetRandomNumber(&random, sizeof random) != 0) return "AniT: falha ao gerar PIN.";
    /* Connecting a UDP socket selects the local route without sending a packet. */
    Socket route = socket(AF_INET, SOCK_DGRAM, 0);
    if (route == BAD) return "AniT: rede indisponivel.";
    struct sockaddr_in probe = endpoint(htonl(0xc0000201u), PORT), local;
    socklen_t len = sizeof local;
    int route_ok = connect(route, (struct sockaddr *)&probe, sizeof probe) == 0 &&
        getsockname(route, (struct sockaddr *)&local, &len) == 0 && local.sin_addr.s_addr != 0;
    close_socket(route);
    if (!route_ok) return "AniT: conecte o PS5 a rede local.";
    local.sin_port = htons(PORT);
#endif
    snprintf(pin, sizeof pin, "%06u", random % 1000000);
    destination_usb = 0;
#ifdef _WIN32
    if (!find_destination("receiver-test")) return "AniT: destino de teste indisponivel.";
#else
    if (!find_destination("/data/AniT")) {
        char folder[] = "/mnt/usb0/AniT";
        for (; folder[8] <= '3'; ++folder[8]) {
            if (find_destination(folder)) { destination_usb = 1; break; }
        }
        if (!destination_usb) return "AniT: conecte um pendrive gravavel para receber.";
    }
#endif
    const unsigned char *ip = (const unsigned char *)&local.sin_addr;
    snprintf(address, sizeof address, "%u.%u.%u.%u:%u", ip[0], ip[1], ip[2], ip[3], PORT);
#ifdef _WIN32
    listener = socket(AF_INET, SOCK_STREAM, 0);
#else
    listener = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
#endif
    if (listener == BAD) return "AniT: falha ao abrir servidor TCP.";
#ifdef _WIN32
    unsigned long mode = 1;
    if (ioctlsocket(listener, FIONBIO, &mode)) {
        receive_stop();
        return "AniT: falha ao configurar servidor TCP.";
    }
#else
    int reuse = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse);
#endif
    if (bind(listener, (struct sockaddr *)&local, sizeof local) || listen(listener, 4)) {
        receive_stop();
        return "AniT: porta 7070 indisponivel.";
    }
    failures = revision = 0;
    return NULL;
}

static void reply(const char *status, const char *type, const char *message)
{
    body = message;
    body_bytes = strlen(message);
    response_bytes = snprintf(response, sizeof response,
        "HTTP/1.1 %s\r\nConnection: close\r\nContent-Type: %s; charset=utf-8\r\n"
        "Content-Length: %u\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n\r\n",
        status, type, (unsigned)body_bytes);
}

static void message(const char *status, const char *text)
{
    reply(status, "text/plain", text);
}

static void save_bytes(const char *data, size_t n)
{
    if (n > remaining) { message("400 Bad Request", "Tamanho incorreto."); return; }
    size_t sample = sizeof prefix - prefix_used;
    if (sample > n) sample = n;
    memcpy(prefix + prefix_used, data, sample);
    prefix_used += sample;
    if (prefix_used == sizeof prefix && memcmp(prefix + 4, "ftyp", 4)) {
        message("415 Unsupported Media Type", "Escolha um arquivo MP4.");
        return;
    }
    while (n) {
        int wrote = (int)file_write(output, data, (unsigned)n);
        if (wrote <= 0) { message("507 Insufficient Storage", "Falha de gravação no destino."); return; }
        remaining -= wrote;
        n -= wrote;
        data += wrote;
    }
    if (remaining) return;
    int synced = file_sync(output), closed = file_close(output);
    output = -1;
    uint64_t identity = 0;
    if (synced >= 0 && closed >= 0 && episode[0]) {
        const char *error = movie_open(temp);
        int compatible = !error && movie_identity(&identity);
        movie_close();
        if (!compatible) {
            file_remove(temp);
            message("415 Unsupported Media Type", "O player do PS5 exige MP4 H.264 Baseline até 720p.");
            return;
        }
    }
    if (synced < 0 || closed < 0 || replace_file(temp, destination) < 0) {
        file_remove(temp);
        message("507 Insufficient Storage", "O console não conseguiu concluir a gravação.");
        return;
    }
    ++revision;
    if (!bridge_seed(destination, episode, profile, identity, (int64_t)start_position)) {
        message("507 Insufficient Storage", "Vídeo salvo. O PS5 não conseguiu gravar o vínculo de progresso.");
        return;
    }
    message("201 Created", destination_usb ? "Enviado. Abra Pendrive no PS5." :
                                            "Enviado. Abra Armazenamento no PS5.");
}

static int header_is(const char *line, const char *key)
{
    for (; *key; ++key, ++line)
        if (tolower((unsigned char)*line) != (unsigned char)*key) return 0;
    return 1;
}

static void parse(char *end)
{
    char *line = strstr(request, "\r\n");
    *line = 0;
    if (!strcmp(request, "GET / HTTP/1.1")) {
        reply("200 OK", "text/html", anit_receive_page);
        return;
    }
    int pulling = !strcmp(request, "GET /progresso HTTP/1.1");
    if (!pulling && strcmp(request, "POST /episodio HTTP/1.1")) {
        message("404 Not Found", "Abra o endereço exibido no AniT.");
        return;
    }
    uint64_t length = 0;
    int has_length = 0, authorized = 0;
    while (line < end) {
        line += 2;
        char *next = strstr(line, "\r\n");
        *next = 0;
        if (header_is(line, "x-anit-pin:")) {
            const char *value = line + 11;
            while (*value == ' ' || *value == '\t') ++value;
            authorized = !strcmp(value, pin);
        } else if (header_is(line, "x-anit-episode:") || header_is(line, "x-anit-profile:")) {
            char *field = header_is(line, "x-anit-episode:") ? episode : profile;
            const char *value = line + 15;
            while (*value == ' ' || *value == '\t') ++value;
            if (field[0] || !bridge_hex(value, 32)) {
                message("400 Bad Request", "Identificação inválida.");
                return;
            }
            memcpy(field, value, 33);
        } else if (header_is(line, "x-anit-position-ms:")) {
            const char *value = line + 19;
            while (*value == ' ' || *value == '\t') ++value;
            if (!isdigit((unsigned char)*value)) {
                message("400 Bad Request", "Posição inválida."); return;
            }
            while (isdigit((unsigned char)*value) && start_position <= BRIDGE_WEEK_MS)
                start_position = start_position * 10 + (*value++ - '0');
            if (*value || start_position > BRIDGE_WEEK_MS) {
                message("400 Bad Request", "Posição inválida."); return;
            }
        } else if (header_is(line, "content-length:")) {
            const char *value = line + 15;
            while (*value == ' ' || *value == '\t') ++value;
            if (has_length || !isdigit((unsigned char)*value)) {
                message("400 Bad Request", "Tamanho inválido."); return;
            }
            while (isdigit((unsigned char)*value) && length <= 2147483648ULL)
                length = 10 * length + (*value++ - '0');
            if (*value || length > 2147483648ULL) {
                message("413 Content Too Large", "Limite de 2 GiB por episódio."); return;
            }
            has_length = 1;
        } else if (header_is(line, "transfer-encoding:")) {
            message("400 Bad Request", "Envie um arquivo local pelo formulário."); return;
        }
        line = next;
    }
    if (failures >= 10) { message("429 Too Many Requests", "Reabra o envio no PS5 para gerar um novo PIN."); return; }
    if (!authorized) { ++failures; message("403 Forbidden", "Confira o PIN no PS5."); return; }
    if (pulling) {
        uint64_t identity;
        const char *error = movie_open(destination);
        int found = !error && movie_identity(&identity) &&
            bridge_get(destination, identity, progress_reply, sizeof progress_reply);
        movie_close();
        if (found) message("200 OK", progress_reply);
        else message("404 Not Found", "Nenhum progresso de episódio enviado pelo AniT foi salvo neste destino.");
        return;
    }
    if ((episode[0] != 0) != (profile[0] != 0) || (start_position && !episode[0])) {
        message("400 Bad Request", "Vínculo de progresso incompleto.");
        return;
    }
    if (!has_length || length < sizeof prefix) { message("400 Bad Request", "Arquivo vazio ou inválido."); return; }
    output = file_open(temp, O_WRONLY | O_CREAT | O_EXCL | binary_mode, 0600);
    if (output < 0) { message("507 Insufficient Storage", "Destino indisponível."); return; }
    remaining = length;
    save_bytes(end + 4, used - (size_t)(end + 4 - request));
}

void receive_tick(uint64_t now)
{
    if (listener == BAD) return;
    if (client == BAD) {
        client = accept(listener, NULL, NULL);
        if (client == BAD) return;
#ifdef _WIN32
        unsigned long mode = 1;
        if (ioctlsocket(client, FIONBIO, &mode)) { drop(); return; }
#endif
        activity = now;
    }
    if (now - activity > 12000000) { drop(); return; }
    if (response_bytes) {
        const char *data = sent < response_bytes ? response + sent : body + sent - response_bytes;
        size_t left = sent < response_bytes ? response_bytes - sent : response_bytes + body_bytes - sent;
        int n = send(client, data, (int)left, write_flags);
        if (n <= 0) { if (n == 0 || !WOULD_BLOCK) drop(); return; }
        activity = now;
        sent += n;
        if (sent == response_bytes + body_bytes) drop();
        return;
    }
    static char chunk[262144];
    for (int batch = 0; batch < 8 && !response_bytes; ++batch) {
        int n = recv(client, chunk, sizeof chunk, read_flags);
        if (n <= 0) { if (n == 0 || !WOULD_BLOCK) drop(); return; }
        activity = now;
        if (output >= 0) { save_bytes(chunk, n); continue; }
        size_t copy = (size_t)n;
        if (copy > HEADER_LIMIT - used) copy = HEADER_LIMIT - used;
        memcpy(request + used, chunk, copy);
        used += copy;
        request[used] = 0;
        char *end = strstr(request, "\r\n\r\n");
        if (end) {
            parse(end);
            if (copy < (size_t)n && !response_bytes && output >= 0) save_bytes(chunk + copy, n - copy);
        } else if (used == HEADER_LIMIT) message("431 Request Header Fields Too Large", "Pedido muito grande.");
    }
}
