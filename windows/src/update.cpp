#include "update.h"
#include "json.h"
#include <algorithm>

bool Update::read(const std::string &json, const char *system, Update &out) {
    Json page;
    if (!Json::parse(json, page)) return false;
    const Json &mine = page[system];
    double version = page["version"].number;
    std::string path = mine["path"].text, sum = mine["sha256"].text;
    if (!(version >= 1 && version < 1e6) || path.empty() || path.size() > 100 || path[0] == '/' || path.find("..") != std::string::npos) return false;
    auto plain = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '/'; };
    auto hex = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); };
    if (!std::all_of(path.begin(), path.end(), plain) || sum.size() != 64 || !std::all_of(sum.begin(), sum.end(), hex)) return false;
    out = {int(version), path, sum};
    return true;
}

const char *say(UpdateNews n) {
    switch (n) {
    case UpdateNews::looking: return "Looking for a newer me...";
    case UpdateNews::getting: return "Found one. Hold on...";
    case UpdateNews::done: return "All updated. Happy now?";
    case UpdateNews::newest: return "I'm already the newest Boo";
    case UpdateNews::unreachable: return "I can't reach the updates right now";
    case UpdateNews::broken: return "That update arrived broken. Try again later";
    case UpdateNews::stuck: return "I can't replace myself here. Move me to another folder first";
    case UpdateNews::unsent: break;
    }
    return "You have an unsent message. Send or erase it first";
}
