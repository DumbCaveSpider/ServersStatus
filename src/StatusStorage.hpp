#pragma once

#include <Geode/Geode.hpp>
#include <string>
#include <vector>


struct StoredNode
{
    std::string id;
    std::string name;
    std::string url;
    bool online = false;
    std::string last_ping;
    std::string method = "GET";
    std::string body;
    bool checked = false;
    bool enabled = true;
};

namespace StatusStorage
{
    std::vector<StoredNode> load();
    // Add the built-in servers once
    void initializeDefaults();
    // Save nodes
    void save(std::vector<StoredNode> const &nodes);

    // Helpers
    std::optional<StoredNode> getById(std::vector<StoredNode> const &nodes, std::string const &id);
    void upsertNode(std::vector<StoredNode> &nodes, StoredNode const &node);
    void removeById(std::vector<StoredNode> &nodes, std::string const &id);
}
