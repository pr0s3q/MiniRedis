#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

class Database
{
public:
    Database() = default;
    ~Database() = default;

    Database(Database const& database) = delete;
    Database(Database&& database) = delete;
    Database& operator=(Database const& database) = delete;
    Database& operator=(Database&& database) = delete;

    void Set(const std::string& key, const std::string& value);
    std::optional<std::string> Get(const std::string& key);
    bool Delete(const std::string& key);

    // Returns 0 if success
    // Returns -1 if record for given key does not exist
    // Returns -2 if invalid_argument is thrown
    // Returns -3 if out_of_range is thrown
    // Returns -4 if number converted to string, cannot be incremented any further (is INT32_MAX)
    int Increment(const std::string& key);

private:
    std::unordered_map<std::string, std::string> m_dictionary;
    std::mutex m_mutex;
};
