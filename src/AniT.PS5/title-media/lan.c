#include "lan.h"
#include <stdio.h>
#include <string.h>
#include <errno.h>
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
#include <poll.h>

#include <unistd.h>
typedef int Socket;
#define BAD (-1)
#define close_socket close
#endif

static struct sockaddr_in peer;
static char resource[96];
static int64_t file_size;

static char range_error[160];

static void tcp_error(const char *step, int code)
{
    const unsigned char *ip = (const unsigned char *)&peer.sin_addr;
    snprintf(range_error, sizeof range_error, "%.45s (%d) - %u.%u.%u.%u:%u",
             step, code, ip[0], ip[1], ip[2], ip[3], (unsigned)ntohs(peer.sin_port));
}

static int socket_error(void)
{
#ifdef _WIN32
    return WSAGetLastError();
#else
    return errno;
#endif
}

static int ready(Socket fd, int writing, int milliseconds)
{
#ifdef _WIN32
    fd_set set;
    FD_ZERO(&set);
    FD_SET(fd, &set);
    struct timeval timeout = {milliseconds / 1000, (milliseconds % 1000) * 1000};
    return select(0, writing ? NULL : &set, writing ? &set : NULL, NULL, &timeout) == 1;
#else
    struct pollfd item = {fd, writing ? POLLOUT : POLLIN, 0};
    return poll(&item, 1, milliseconds) > 0 && (item.revents & (item.events | POLLERR | POLLHUP));
#endif
}

static Socket connect_pc(void)
{
    int type = SOCK_STREAM;
#ifndef _WIN32
    type |= SOCK_NONBLOCK;
#endif
    Socket fd = socket(AF_INET, type, 0);
    if (fd == BAD) { tcp_error("Abrir socket TCP", socket_error()); return BAD; }
#ifdef _WIN32
    unsigned long mode = 1;
    if (ioctlsocket(fd, FIONBIO, &mode) < 0) {
        tcp_error("Configurar socket TCP", socket_error());
        close_socket(fd);
        return BAD;
    }
#endif
    int error = 0;
    socklen_t len = sizeof error;
    if (connect(fd, (struct sockaddr *)&peer, sizeof peer) == 0) return fd;
    int status = socket_error();
#ifdef _WIN32
    int pending = status == WSAEWOULDBLOCK || status == WSAEINPROGRESS;
#else
    int pending = status == EINPROGRESS || status == EWOULDBLOCK;
#endif
    if (!pending) tcp_error("Conectar ao PC", status);
    else if (!ready(fd, 1, 4000)) tcp_error("Conexao TCP sem resposta em 4s", 0);
    else if (getsockopt(fd, SOL_SOCKET, SO_ERROR, (void *)&error, &len) < 0)
        tcp_error("Verificar conexao TCP", socket_error());
    else if (error) tcp_error("Conectar ao PC", error);
    else return fd;
    close_socket(fd);
    return BAD;
}

static int get_range(int64_t start, unsigned char *dest, size_t count, int64_t *total)
{
    Socket fd = connect_pc();
    if (fd == BAD) return 0;
    char buf[4096];
    const unsigned char *ip = (const unsigned char *)&peer.sin_addr;
    long long last = start + (long long)count - 1;
    int n = snprintf(buf, sizeof buf, "GET %s HTTP/1.1\r\nHost: %u.%u.%u.%u:%u\r\nRange: bytes=%lld-%lld\r\nConnection: close\r\n\r\n",
                     resource, ip[0], ip[1], ip[2], ip[3], (unsigned)ntohs(peer.sin_port), (long long)start, last);
    tcp_error("Enviar pedido HTTP", 0);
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
    if (!end) { tcp_error("Cabecalho HTTP incompleto", (int)used); goto finish; }
    *end = 0;
    if (strncmp(buf, "HTTP/1.", 7) || strlen(buf) < 12 || strncmp(buf + 8, " 206", 4)) {
        int status = 0;
        sscanf(buf, "HTTP/%*u.%*u %d", &status);
        tcp_error("PC respondeu HTTP", status);
        goto finish;
    }
    long long first = -1, final = -1, size = -1;
    char *line = strstr(buf, "\r\n");
    while (line) {
        line += 2;
        const char name[] = "content-range:";
        size_t i = 0;
        while (i < sizeof name - 1) {
            char c = line[i];
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            if (c != name[i]) break;
            ++i;
        }
        if (i == sizeof name - 1) {
            if (sscanf(line + i, " bytes %lld-%lld/%lld", &first, &final, &size) != 3)
                size = -1;
            break;
        }
        line = strstr(line, "\r\n");
    }
    if (first != start || final != last || size <= last || (*total && size != *total)) {
        tcp_error("Content-Range invalido", 206);
        goto finish;
    }
    tcp_error("Corpo HTTP incompleto", 206);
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
    if (!get_range(0, &first, 1, &file_size)) return range_error;
    *length = file_size;
    return NULL;
}
