#include "net/HttpClient.h"

#if !defined(_WIN32) && !defined(__APPLE__)
#  if defined(EGE_HAVE_CURL)
#    include <curl/curl.h>
#  endif

namespace ege {

#  if defined(EGE_HAVE_CURL)
namespace {
size_t curlWriteCb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* body = static_cast<std::vector<uint8_t>*>(userdata);
    const size_t total = size * nmemb;
    if (body->size() + total > 16u * 1024u * 1024u) return 0;
    const auto* b = reinterpret_cast<const uint8_t*>(ptr);
    body->insert(body->end(), b, b + total);
    return total;
}
}  // namespace

HttpResponse httpGet(const std::string& url, const std::string& userAgent, int timeoutMs) {
    HttpResponse resp;
    CURL* curl = curl_easy_init();
    if (!curl) {
        resp.error = "curl_easy_init failed";
        return resp;
    }
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_USERAGENT, userAgent.c_str());
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, static_cast<long>(timeoutMs));
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    const CURLcode rc = curl_easy_perform(curl);
    if (rc != CURLE_OK) {
        resp.error = curl_easy_strerror(rc);
    } else {
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        resp.statusCode = static_cast<int>(status);
    }
    curl_easy_cleanup(curl);
    return resp;
}
#  else
HttpResponse httpGet(const std::string&, const std::string&, int) {
    HttpResponse resp;
    resp.error = "HTTP client not built (libcurl unavailable)";
    return resp;
}
#  endif

}  // namespace ege
#endif
