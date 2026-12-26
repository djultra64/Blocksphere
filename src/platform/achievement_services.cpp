#include "achievement_services.h"
#include <array>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <wincred.h>
#else
#include <curl/curl.h>
#if defined(__APPLE__)
#include <Security/Security.h>
#elif defined(BLOCKSPHERE_SECRET_SERVICE)
#include <libsecret/secret.h>
#endif
#endif

namespace tetrisphere::achievements {
constexpr size_t limit = 8 * 1024 * 1024;
#ifdef _WIN32
namespace {
struct Handle {
    HINTERNET value;
    ~Handle() { if (value) WinHttpCloseHandle(value); }
};
constexpr char key[] = "Blocksphere/RetroAchievements";
}
Response post(const std::string& agent, const std::string& data) {
    const std::wstring ua(agent.begin(), agent.end());
    Handle session{WinHttpOpen(ua.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                               nullptr, nullptr, 0)};
    if (!session.value || !WinHttpSetTimeouts(session.value, 4000, 4000, 6000, 8000)) return {};
    Handle server{WinHttpConnect(session.value, L"retroachievements.org", INTERNET_DEFAULT_HTTPS_PORT, 0)};
    if (!server.value) return {};
    Handle request{WinHttpOpenRequest(server.value, L"POST", L"/dorequest.php", nullptr,
                                     nullptr, nullptr, WINHTTP_FLAG_SECURE)};
    DWORD disabled = WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_COOKIES;
    const auto bytes = static_cast<DWORD>(data.size());
    if (!request.value || !WinHttpSetOption(request.value, WINHTTP_OPTION_DISABLE_FEATURE,
                                             &disabled, sizeof(disabled)) ||
        !WinHttpSendRequest(request.value, L"Content-Type: application/x-www-form-urlencoded",
                            DWORD(-1), const_cast<char*>(data.data()), bytes, bytes, 0) ||
        !WinHttpReceiveResponse(request.value, nullptr)) return {};
    DWORD code = 0, size = sizeof(code);
    if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             nullptr, &code, &size, nullptr)) return {};
    Response result{int(code), {}};
    std::array<char, 16384> buffer;
    for (;;) {
        DWORD n = 0;
        if (!WinHttpReadData(request.value, buffer.data(), DWORD(buffer.size()), &n)) return {};
        if (!n) return result;
        if (result.body.size() + n > limit) return {-1, {}};
        result.body.append(buffer.data(), n);
    }
}
Credential restore() {
    PCREDENTIALA record = nullptr;
    if (!CredReadA(key, CRED_TYPE_GENERIC, 0, &record)) return {};
    Credential value;
    if (record->UserName && record->CredentialBlobSize)
        value = {record->UserName, {reinterpret_cast<char*>(record->CredentialBlob), record->CredentialBlobSize}};
    CredFree(record);
    return value;
}
bool remember(const Credential& credential) {
    CREDENTIALA item{};
    item.Type = CRED_TYPE_GENERIC;
    item.TargetName = const_cast<char*>(key);
    item.UserName = const_cast<char*>(credential.user.c_str());
    item.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char*>(credential.token.data()));
    item.CredentialBlobSize = DWORD(credential.token.size());
    item.Persist = CRED_PERSIST_LOCAL_MACHINE;
    return CredWriteA(&item, 0);
}
bool forget() {
    return CredDeleteA(key, CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;
}
#else
Response post(const std::string& agent, const std::string& data) {
    static const bool ready = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    auto* handle = ready ? curl_easy_init() : nullptr;
    if (!handle) return {};
    Response result;
    auto append = +[](char* bytes, size_t size, size_t count, void* userdata) -> size_t {
        auto& output = *static_cast<std::string*>(userdata);
        if (size && count > (limit - output.size()) / size) return 0;
        output.append(bytes, size * count);
        return size * count;
    };
    curl_easy_setopt(handle, CURLOPT_URL, "https://retroachievements.org/dorequest.php");
    curl_easy_setopt(handle, CURLOPT_POSTFIELDS, data.c_str());
    curl_easy_setopt(handle, CURLOPT_USERAGENT, agent.c_str());
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, append);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, &result.body);
    curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(handle, CURLOPT_TIMEOUT, 15L);
    long code = 0;
    if (curl_easy_perform(handle) == CURLE_OK &&
        curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &code) == CURLE_OK)
        result.code = int(code);
    curl_easy_cleanup(handle);
    return result;
}
#if defined(__APPLE__)
namespace {
struct KeychainQuery {
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    KeychainQuery() {
        if (query) {
            CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
            CFDictionarySetValue(query, kSecAttrService, CFSTR("Blocksphere/RetroAchievements"));
            CFDictionarySetValue(query, kSecAttrAccount, CFSTR("Player"));
        }
    }
    ~KeychainQuery() { if (query) CFRelease(query); }
};
}
Credential restore() {
    KeychainQuery item;
    if (!item.query) return {};
    CFDictionarySetValue(item.query, kSecReturnData, kCFBooleanTrue);
    CFTypeRef result = nullptr;
    if (SecItemCopyMatching(item.query, &result) != errSecSuccess || !result) return {};
    Credential credential;
    if (CFGetTypeID(result) == CFDataGetTypeID()) {
        const auto data = static_cast<CFDataRef>(result);
        const auto length = CFDataGetLength(data);
        if (length > 0) {
            const std::string value(reinterpret_cast<const char*>(CFDataGetBytePtr(data)), length);
            const auto split = value.find('\n');
            if (split != std::string::npos)
                credential = {value.substr(0, split), value.substr(split + 1)};
        }
    }
    CFRelease(result);
    return credential;
}
bool remember(const Credential& credential) {
    KeychainQuery item;
    if (!item.query) return false;
    const std::string value = credential.user + "\n" + credential.token;
    auto data = CFDataCreate(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(value.data()), value.size());
    if (!data) return false;
    const void* keys[] = {kSecValueData};
    const void* values[] = {data};
    auto changes = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    auto status = changes ? SecItemUpdate(item.query, changes) : errSecAllocate;
    if (status == errSecItemNotFound) {
        CFDictionarySetValue(item.query, kSecValueData, data);
        status = SecItemAdd(item.query, nullptr);
    }
    if (changes) CFRelease(changes);
    CFRelease(data);
    return status == errSecSuccess;
}
bool forget() {
    KeychainQuery item;
    if (!item.query) return false;
    const auto status = SecItemDelete(item.query);
    return status == errSecSuccess || status == errSecItemNotFound;
}
#elif defined(BLOCKSPHERE_SECRET_SERVICE)
static const SecretSchema schema = {"org.blocksphere.RetroAchievements", SECRET_SCHEMA_NONE,
                                    {{"service", SECRET_SCHEMA_ATTRIBUTE_STRING}, {nullptr, {}}}};
Credential restore() {
    char* secret = secret_password_lookup_sync(&schema, nullptr, nullptr, "service", "Blocksphere", nullptr);
    if (!secret) return {};
    std::string value(secret);
    secret_password_free(secret);
    auto split = value.find('\n');
    if (split == std::string::npos) return {};
    return {value.substr(0, split), value.substr(split + 1)};
}
bool remember(const Credential& credential) {
    const auto value = credential.user + "\n" + credential.token;
    return secret_password_store_sync(&schema, SECRET_COLLECTION_DEFAULT, "Blocksphere RetroAchievements",
                                      value.c_str(), nullptr, nullptr, "service", "Blocksphere", nullptr);
}
bool forget() {
    GError* error = nullptr;
    secret_password_clear_sync(&schema, nullptr, &error, "service", "Blocksphere", nullptr);
    if (!error) return true;
    g_error_free(error);
    return false;
}
#else
Credential restore() { return {}; }
bool remember(const Credential&) { return false; }
bool forget() { return true; }
#endif
#endif
}
