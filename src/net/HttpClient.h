#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ege {

struct HttpResponse {
    int statusCode = 0;
    std::vector<uint8_t> body;
    std::string error;

    [[nodiscard]] bool ok() const noexcept {
        return statusCode >= 200 && statusCode < 300 && !body.empty();
    }
};

/// Lightweight cross-platform synchronous HTTP/HTTPS GET client (safe to call from worker threads).
/// Uses native OS stacks (WinHTTP on Windows, NSURLSession on macOS, libcurl on Linux) -> ZERO extra DLLs on Win/Mac!
HttpResponse httpGet(const std::string& url,
                     const std::string& userAgent = "ExifGuiEditor/2.0",
                     int timeoutMs = 10000);

}  // namespace ege
