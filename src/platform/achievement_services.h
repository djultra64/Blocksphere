#pragma once
#include <string>

namespace tetrisphere::achievements {
struct Response { int code = -2; std::string body; };
struct Credential { std::string user, token; };
Response post(const std::string& agent, const std::string& data);
Credential restore();
bool remember(const Credential& credential);
bool forget();
}
