#include "StatusStorage.hpp"
#include <matjson.hpp>
#include <Geode/Geode.hpp>
#include <algorithm>

using namespace geode::prelude;
using namespace geode::utils;

namespace status
{
    std::string storagePath()
    {
        // store under the mod's save directory
        return (Mod::get()->getSaveDir() / "status.json").string();
    }

    bool computeAllOnline(std::vector<StoredNode> const &nodes)
    {
        if (nodes.empty())
            return true;
        for (auto const &n : nodes)
            if (n.enabled && n.checked && !n.online)
                return false;
        return true;
    }

    std::vector<StoredNode> const &defaultServers()
    {
        static const std::vector<StoredNode> servers{
            {"boomlings", "Boomlings", "http://www.boomlings.com/database/getGJLevels21.php", false, "", "POST", "type=2&secret=Wmfd2893gb7"},
            {"geode-sdk", "GeodeSDK", "https://api.geode-sdk.org", false, "", "GET", ""},
            {"argon", "Argon", "https://argon.globed.dev/", false, "", "GET", ""},
        };
        return servers;
    }
}

std::vector<StoredNode> StatusStorage::load()
{
    std::vector<StoredNode> out;
    auto str = file::readString(status::storagePath()).unwrapOr("");
    if (str.empty())
        return out;
    auto json = matjson::parse(str).unwrapOr(matjson::Value());
    auto nodesVal = json["nodes"];
    if (nodesVal.isArray())
    {
        for (auto const &v : nodesVal)
        {
            StoredNode n;
            n.id = v["id"].asString().unwrapOr("");
            n.name = v["name"].asString().unwrapOr("");
            n.url = v["url"].asString().unwrapOr("");
            n.online = v["online"].asBool().unwrapOr(false);
            n.last_ping = v["last_ping"].asString().unwrapOr("");
            n.method = v["method"].asString().unwrapOr("GET");
            n.body = v["body"].asString().unwrapOr("");
            n.checked = v["checked"].asBool().unwrapOr(!n.last_ping.empty());
            n.enabled = v["enabled"].asBool().unwrapOr(true);
            if (!n.id.empty())
                out.push_back(std::move(n));
        }
    }
    return out;
}

void StatusStorage::initializeDefaults()
{
    if (Mod::get()->getSavedValue<bool>("default_servers_initialized", false))
        return;

    auto nodes = load();
    for (auto const &server : status::defaultServers())
    {
        if (!getById(nodes, server.id))
            upsertNode(nodes, server);
    }
    save(nodes);
    Mod::get()->setSavedValue<bool>("default_servers_initialized", true);
}

void StatusStorage::save(std::vector<StoredNode> const &nodes)
{
    std::vector<matjson::Value> arr;
    arr.reserve(nodes.size());
    for (auto const &n : nodes)
    {
        matjson::Value o;
        o.set("id", n.id);
        o.set("name", n.name);
        o.set("url", n.url);
        o.set("online", n.online);
        o.set("last_ping", n.last_ping);
        o.set("method", n.method);
        o.set("body", n.body);
        o.set("checked", n.checked);
        o.set("enabled", n.enabled);
        arr.emplace_back(o);
    }
    matjson::Value root;
    root.set("nodes", arr);
    root.set("all_online", status::computeAllOnline(nodes));
    auto dump = root.dump();
    file::writeString(status::storagePath(), dump).unwrap();
}

std::optional<StoredNode> StatusStorage::getById(std::vector<StoredNode> const &nodes, std::string const &id)
{
    for (auto const &n : nodes)
        if (n.id == id)
            return n;
    return std::nullopt;
}

void StatusStorage::upsertNode(std::vector<StoredNode> &nodes, StoredNode const &node)
{
    for (auto &n : nodes)
        if (n.id == node.id)
        {
            n = node;
            return;
        }
    nodes.push_back(node);
}

void StatusStorage::removeById(std::vector<StoredNode> &nodes, std::string const &id)
{
    nodes.erase(std::remove_if(nodes.begin(), nodes.end(), [&](auto const &n)
                               { return n.id == id; }),
                nodes.end());
}
