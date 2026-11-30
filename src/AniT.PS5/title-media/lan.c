#include "lan.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Socket;
#define BAD INVALID_SOCKET
#define close_socket closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <fcntl.h>
#include <unistd.h>
typedef int Socket;
#define BAD (-1)
#define close_socket close
#endif

static struct sockaddr_in peer;
static char resource[96];
static int64_t file_size;

static int ready(Socket fd, int writing, int milliseconds)
{
#ifndef _WIN32
    if (fd < 0 || fd >= FD_SETSIZE) return 0;
#endif
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    struct timeval timeout = {milliseconds / 1000, (milliseconds % 1000) * 1000};
    return select((int)fd + 1, writing ? NULL : &set, writing ? &set : NULL, NULL, &timeout) == 1;
}

static Socket connect_pc(void)
{
    Socket fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == BAD) return BAD;
#ifdef _WIN32
    unsigned long mode = 1;
    int rc = ioctlsocket(fd, FIONBIO, &mode);
#else
    int rc = fcntl(fd, F_SETFL, O_NONBLOCK);
#endif
    int error = 0;
    socklen_t len = sizeof error;
    if (rc < 0 || (connect(fd, (struct sockaddr *)&peer, sizeof peer) < 0 &&
        (!ready(fd, 1, 1500) || getsockopt(fd, SOL_SOCKET, SO_ERROR, (void *)&error, &len) || error))) {
        close_socket(fd);
        return BAD;
    }
    return fd;
}

static int get_range(int64_t start, unsigned char *dest, size_t count, int64_t *total)
{
    Socket fd = connect_pc();
    if (fd == BAD) return 0;
    char buf[4096];
    char ip[INET_ADDRSTRLEN];
    if (!inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof ip)) { close_socket(fd); return 0; }
    long long last = start + (long long)count - 1;
    int n = snprintf(buf, sizeof buf, "GET %s HTTP/1.1\r\nHost: %s:%u\r\nRange: bytes=%lld-%lld\r\nConnection: close\r\n\r\n",
                     resource, ip, (unsigned)ntohs(peer.sin_port), (long long)start, last);
    int sent = 0, ok = 0;
    while (sent < n && ready(fd, 1, 1500)) {
        int bytes = send(fd, buf + sent, n - sent, 0);
        if (bytes <= 0) break;
        sent += bytes;
    }
    if (sent != n) goto finish;
    size_t used = 0;
    char *end = NULL;
    while (used < sizeof buf - 1 && ready(fd, 0, 1800)) {
        int bytes = recv(fd, buf + used, sizeof buf - 1 - used, 0);
        if (bytes <= 0) break;
        used += bytes;
        buf[used] = 0;
        end = strstr(buf, "\r\n\r\n");
        if (end) break;
    }
    if (!end) goto finish;
    *end = 0;
    char *range = strstr(buf, "\r\nContent-Range: bytes ");
    long long first, final, size;
    if (strncmp(buf, "HTTP/1.1 206 ", 13) || !range ||
        sscanf(range, "\r\nContent-Range: bytes %lld-%lld/%lld", &first, &final, &size) != 3 ||
        first != start || final != last || size <= last || (*total && size != *total)) goto finish;
    size_t received = used - (size_t)(end + 4 - buf);
    if (received > count) goto finish;
    memcpy(dest, end + 4, received);
    while (received < count && ready(fd, 0, 1800)) {
        int bytes = recv(fd, (char *)dest + received, (int)(count - received), 0);
        if (bytes <= 0) break;
        received += bytes;
    }
    if (received == count) { *total = size; ok = 1; }
finish:
    close_socket(fd);
    return ok;
}

int lan_read(int64_t offset, void *dst, size_t count)
{
    if (offset < 0 || offset > file_size || count > (uint64_t)(file_size-offset)) return 0;
    return !count || get_range(offset, dst, count, &file_size);
}

const char *lan_open(int64_t *length)
{
    Socket fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd == BAD) return "Rede indisponivel.";
    int on = 1;
    struct sockaddr_in dest = {0};
    dest.sin_family = AF_INET;
#ifndef _WIN32
    dest.sin_len = sizeof dest;
#endif
    dest.sin_port = htons(48765);
    dest.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    const char query[] = "AniT discover 1";
    char reply[160] = {0};
    socklen_t len = sizeof peer;
    int bytes = -1;
    if (!setsockopt(fd, SOL_SOCKET, SO_BROADCAST, (void *)&on, sizeof on)) {
        for (int retry = 0; retry < 3 && bytes < 0; ++retry) {
            sendto(fd, query, sizeof query-1, 0, (struct sockaddr *)&dest, sizeof dest);
            if (ready(fd, 0, 500)) bytes = recvfrom(fd, reply, sizeof reply-1, 0, (struct sockaddr *)&peer, &len);
        }
    }
    close_socket(fd);
    if (bytes <= 0) return "PC ausente. Inicie o servidor ou selecione Pendrive.";
    unsigned port, index;
    char token[49] = {0}, extra;
    if (sscanf(reply, "AniT/1 %u %48[0123456789abcdef] %u%c", &port, token, &index, &extra) != 3 ||
        !port || port > 65535 || strlen(token) != 48) return "Resposta do PC invalida.";
    peer.sin_port = htons(port);
    snprintf(resource, sizeof resource, "/%s/media/%u", token, index);
    file_size = 0;
    unsigned char first;
    if (!get_range(0, &first, 1, &file_size)) return "PC encontrado. Falha no HTTP Range.";
    *length = file_size;
    return NULL;
}
