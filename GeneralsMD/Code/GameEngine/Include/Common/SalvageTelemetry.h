#pragma once

// TheSuperHackers @feature Copilot 12/12/2026 Export opt-in read-only diagnostics without waiting for a monitor.
bool salvageTelemetryEnabled();
bool salvageTelemetryEmit(const char *category, unsigned frame, const char *jsonData);
bool salvageTelemetryTakeUnitRequest(unsigned &objectId, char requestId[33]);
bool salvageTelemetryTakeAreaRequest(int &x, int &y, unsigned &radius, char requestId[33]);
bool salvageTelemetryPatrol(unsigned objectId, int &route, int &next, int &direction,
                            unsigned &lastProgress, unsigned &trafficWait, bool &truncated,
                            bool *ordered = nullptr);
enum SalvageTelemetryFailure {
    SALVAGE_TELEMETRY_OK = 0,
    SALVAGE_TELEMETRY_BAD_SESSION,
    SALVAGE_TELEMETRY_EVENT_FAILED,
    SALVAGE_TELEMETRY_THREAD_FAILED,
    SALVAGE_TELEMETRY_WINSOCK_FAILED,
    SALVAGE_TELEMETRY_SOCKET_FAILED,
    SALVAGE_TELEMETRY_BIND_FAILED,
    SALVAGE_TELEMETRY_NONBLOCKING_FAILED,
    SALVAGE_TELEMETRY_ADDRESS_FAILED
};
SalvageTelemetryFailure salvageTelemetryFailure();
void salvageTelemetryEscape(const char *text, char *out, unsigned outSize);
