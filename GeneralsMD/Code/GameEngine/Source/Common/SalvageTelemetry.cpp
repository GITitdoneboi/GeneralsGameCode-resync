#include "PreRTS.h"
#include "Common/SalvageTelemetry.h"

#include <winsock.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
const unsigned QUEUE_SIZE = 256;
const unsigned REQUEST_SIZE = 32;
const unsigned AREA_REQUEST_SIZE = 4;
const unsigned MESSAGE_SIZE = 1536;
const unsigned MONITOR_PORT = 46193;
struct Message { char category[24]; unsigned frame; char data[MESSAGE_SIZE]; };
struct UnitRequest { unsigned id; char token[33]; };
struct AreaRequest { int x, y; unsigned radius; char token[33]; };
struct Telemetry {
    CRITICAL_SECTION lock;
    HANDLE wake;
    Message messages[QUEUE_SIZE];
    UnitRequest requests[REQUEST_SIZE];
    AreaRequest areaRequests[AREA_REQUEST_SIZE];
    unsigned read, write, count;
    unsigned requestRead, requestWrite, requestCount;
    unsigned areaRead, areaWrite, areaCount;
    volatile LONG dropped;
    volatile LONG failed;
    char session[65];
};
static Telemetry telemetry = {};
// 0=uninitialized, 1=initializing, 2=ready, -1=disabled/failed.
static volatile LONG state = 0;

static bool safeToken(const char *text, size_t max)
{
    const size_t n = strlen(text);
    if (!n || n > max) return false;
    for (size_t i = 0; i < n; ++i) {
        const char c = text[i];
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') &&
            !(c >= '0' && c <= '9') && c != '-' && c != '_' && c != '.')
            return false;
    }
    return true;
}

static void receiveRequests(SOCKET socket)
{
    for (unsigned i = 0; i < REQUEST_SIZE; ++i) {
        char buffer[128] = {};
        sockaddr_in from = {};
        int fromLen = sizeof(from);
        const int length = recvfrom(socket, buffer, sizeof(buffer) - 1, 0,
                                    reinterpret_cast<sockaddr *>(&from), &fromLen);
        if (length == SOCKET_ERROR) break;
        if (from.sin_addr.s_addr != htonl(INADDR_LOOPBACK) ||
            from.sin_port != htons(MONITOR_PORT)) continue;
        unsigned id = 0;
        int x = 0, y = 0;
        unsigned radius = 0;
        char token[33] = {}, extra = 0;
        const bool unit = sscanf(buffer, "unit %u %32s %c", &id, token, &extra) == 2;
        const bool area = !unit && sscanf(buffer, "area %7d %7d %5u %32s %c",
            &x, &y, &radius, token, &extra) == 4 &&
            x >= -100000 && x <= 100000 && y >= -100000 && y <= 100000 &&
            radius >= 1 && radius <= 2000;
        if ((!unit && !area) || !safeToken(token, 32))
            continue;
        if (!TryEnterCriticalSection(&telemetry.lock)) {
            InterlockedIncrement(&telemetry.dropped);
            continue;
        }
        if (area) {
            if (telemetry.areaCount == AREA_REQUEST_SIZE) InterlockedIncrement(&telemetry.dropped);
            else {
                AreaRequest &r = telemetry.areaRequests[telemetry.areaWrite];
                r.x = x; r.y = y; r.radius = radius;
                memcpy(r.token, token, strlen(token) + 1);
                telemetry.areaWrite = (telemetry.areaWrite + 1) % AREA_REQUEST_SIZE;
                ++telemetry.areaCount;
            }
        } else if (telemetry.requestCount == REQUEST_SIZE) InterlockedIncrement(&telemetry.dropped);
        else {
            UnitRequest &r = telemetry.requests[telemetry.requestWrite];
            r.id = id;
            memcpy(r.token, token, strlen(token) + 1);
            telemetry.requestWrite = (telemetry.requestWrite + 1) % REQUEST_SIZE;
            ++telemetry.requestCount;
        }
        LeaveCriticalSection(&telemetry.lock);
    }
}

static DWORD WINAPI telemetryWorker(void *)
{
    WSADATA data;
    if (WSAStartup(MAKEWORD(1, 1), &data) != 0) {
        InterlockedExchange(&telemetry.failed, SALVAGE_TELEMETRY_WINSOCK_FAILED);
        return 0;
    }
    SOCKET socketHandle = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in local = {};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    u_long nonblocking = 1;
    SalvageTelemetryFailure failure = SALVAGE_TELEMETRY_OK;
    if (socketHandle == INVALID_SOCKET) failure = SALVAGE_TELEMETRY_SOCKET_FAILED;
    else if (bind(socketHandle, reinterpret_cast<sockaddr *>(&local), sizeof(local)) == SOCKET_ERROR)
        failure = SALVAGE_TELEMETRY_BIND_FAILED;
    else if (ioctlsocket(socketHandle, FIONBIO, &nonblocking) == SOCKET_ERROR)
        failure = SALVAGE_TELEMETRY_NONBLOCKING_FAILED;
    if (failure != SALVAGE_TELEMETRY_OK) {
        if (socketHandle != INVALID_SOCKET) closesocket(socketHandle);
        WSACleanup();
        InterlockedExchange(&telemetry.failed, failure);
        return 0;
    }
    int localLen = sizeof(local);
    if (getsockname(socketHandle, reinterpret_cast<sockaddr *>(&local), &localLen) == SOCKET_ERROR) {
        closesocket(socketHandle);
        WSACleanup();
        InterlockedExchange(&telemetry.failed, SALVAGE_TELEMETRY_ADDRESS_FAILED);
        return 0;
    }
    sockaddr_in destination = {};
    destination.sin_family = AF_INET;
    destination.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    destination.sin_port = htons(MONITOR_PORT);
    while (true) {
        WaitForSingleObject(telemetry.wake, 50);
        receiveRequests(socketHandle);
        for (unsigned i = 0; i < QUEUE_SIZE; ++i) {
            Message item;
            if (!TryEnterCriticalSection(&telemetry.lock)) break;
            const bool available = telemetry.count != 0;
            if (available) {
                item = telemetry.messages[telemetry.read];
                telemetry.read = (telemetry.read + 1) % QUEUE_SIZE;
                --telemetry.count;
            }
            LeaveCriticalSection(&telemetry.lock);
            if (!available) break;
            SYSTEMTIME now;
            GetSystemTime(&now);
            char packet[MESSAGE_SIZE + 384];
            const int size = snprintf(packet, sizeof(packet),
                "{\"version\":1,\"timestamp\":\"%04u-%02u-%02uT%02u:%02u:%02u.%03uZ\","
                "\"session\":\"%s\",\"peer\":%lu,\"port\":%u,\"category\":\"%s\","
                "\"frame\":%u,\"dropped\":%ld,\"data\":%s}",
                now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond,
                now.wMilliseconds, telemetry.session, (unsigned long)GetCurrentProcessId(),
                (unsigned)ntohs(local.sin_port), item.category, item.frame,
                InterlockedCompareExchange(&telemetry.dropped, 0, 0), item.data);
            if (size <= 0 || static_cast<size_t>(size) >= sizeof(packet) ||
                sendto(socketHandle, packet, size, 0, reinterpret_cast<sockaddr *>(&destination),
                       sizeof(destination)) == SOCKET_ERROR)
                InterlockedIncrement(&telemetry.dropped);
        }
    }
}
}

bool salvageTelemetryEnabled()
{
    LONG s = InterlockedCompareExchange(&state, 1, 0);
    if (s == 0) {
        char enabled[8] = {};
        if (!GetEnvironmentVariableA("GENERALS_SALVAGE_DIAGNOSTICS", enabled, sizeof(enabled)) ||
            strcmp(enabled, "1") != 0) {
            InterlockedExchange(&state, -1);
            return false;
        }
        char session[sizeof(telemetry.session)] = {};
        const DWORD length = GetEnvironmentVariableA("GENERALS_SALVAGE_DIAGNOSTICS_SESSION", session, sizeof(session));
        if (length >= sizeof(session) || (length && !safeToken(session, 64))) {
            InterlockedExchange(&telemetry.failed, SALVAGE_TELEMETRY_BAD_SESSION);
            InterlockedExchange(&state, -1);
            return false;
        }
        if (length) memcpy(telemetry.session, session, length + 1);
        else snprintf(telemetry.session, sizeof(telemetry.session), "unbound-pid-%lu", (unsigned long)GetCurrentProcessId());
        InitializeCriticalSection(&telemetry.lock);
        telemetry.wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (!telemetry.wake) {
            InterlockedExchange(&telemetry.failed, SALVAGE_TELEMETRY_EVENT_FAILED);
            InterlockedExchange(&state, -1);
            return false;
        }
        HANDLE worker = CreateThread(nullptr, 0, telemetryWorker, nullptr, 0, nullptr);
        if (!worker) {
            CloseHandle(telemetry.wake);
            InterlockedExchange(&telemetry.failed, SALVAGE_TELEMETRY_THREAD_FAILED);
            InterlockedExchange(&state, -1);
            return false;
        }
        CloseHandle(worker);
        InterlockedExchange(&state, 2);
        return true;
    }
    return s == 2 && salvageTelemetryFailure() == SALVAGE_TELEMETRY_OK;
}

bool salvageTelemetryEmit(const char *category, unsigned frame, const char *jsonData)
{
    if (!salvageTelemetryEnabled() || !category || !jsonData ||
        !safeToken(category, 23) || strlen(jsonData) >= MESSAGE_SIZE) return false;
    if (!TryEnterCriticalSection(&telemetry.lock)) {
        InterlockedIncrement(&telemetry.dropped);
        return false;
    }
    const bool space = telemetry.count < QUEUE_SIZE;
    if (space) {
        Message &item = telemetry.messages[telemetry.write];
        memcpy(item.category, category, strlen(category) + 1);
        memcpy(item.data, jsonData, strlen(jsonData) + 1);
        item.frame = frame;
        telemetry.write = (telemetry.write + 1) % QUEUE_SIZE;
        ++telemetry.count;
    } else InterlockedIncrement(&telemetry.dropped);
    LeaveCriticalSection(&telemetry.lock);
    if (space) SetEvent(telemetry.wake);
    return space;
}

bool salvageTelemetryTakeUnitRequest(unsigned &objectId, char requestId[33])
{
    if (!salvageTelemetryEnabled() || !TryEnterCriticalSection(&telemetry.lock)) return false;
    const bool available = telemetry.requestCount != 0;
    if (available) {
        const UnitRequest &item = telemetry.requests[telemetry.requestRead];
        objectId = item.id;
        memcpy(requestId, item.token, sizeof(item.token));
        telemetry.requestRead = (telemetry.requestRead + 1) % REQUEST_SIZE;
        --telemetry.requestCount;
    }
    LeaveCriticalSection(&telemetry.lock);
    return available;
}

bool salvageTelemetryTakeAreaRequest(int &x, int &y, unsigned &radius, char requestId[33])
{
    if (!salvageTelemetryEnabled() || !TryEnterCriticalSection(&telemetry.lock)) return false;
    const bool available = telemetry.areaCount != 0;
    if (available) {
        const AreaRequest &item = telemetry.areaRequests[telemetry.areaRead];
        x = item.x; y = item.y; radius = item.radius;
        memcpy(requestId, item.token, sizeof(item.token));
        telemetry.areaRead = (telemetry.areaRead + 1) % AREA_REQUEST_SIZE;
        --telemetry.areaCount;
    }
    LeaveCriticalSection(&telemetry.lock);
    return available;
}

SalvageTelemetryFailure salvageTelemetryFailure()
{
    return static_cast<SalvageTelemetryFailure>(InterlockedCompareExchange(&telemetry.failed, 0, 0));
}

void salvageTelemetryEscape(const char *text, char *out, unsigned outSize)
{
    if (!outSize) return;
    unsigned used = 0;
    if (!text) text = "";
    while (*text && used + 7 < outSize) {
        const unsigned char c = static_cast<unsigned char>(*text++);
        if (c == '"' || c == '\\') {
            out[used++] = '\\';
            out[used++] = static_cast<char>(c);
        } else if (c < 32 || c >= 127) {
            const char hex[] = "0123456789abcdef";
            out[used++] = '\\'; out[used++] = 'u'; out[used++] = '0'; out[used++] = '0';
            out[used++] = hex[c >> 4]; out[used++] = hex[c & 15];
        } else out[used++] = static_cast<char>(c);
    }
    out[used] = 0;
}
