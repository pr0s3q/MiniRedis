#include <Database.hpp>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <optional>
#include <mutex>
#include <string>

void Database::Set(const std::string &key, const std::string &value)
{
    std::scoped_lock lock{ m_mutex };
    m_dictionary.insert_or_assign(key, value);
}

std::optional<std::string> Database::Get(const std::string &key)
{
    std::scoped_lock lock{ m_mutex };
    if (!m_dictionary.contains(key))
        return std::optional<std::string>{ std::nullopt };

    return std::optional{ m_dictionary[key] };
}

bool Database::Delete(const std::string &key)
{
    std::scoped_lock lock{ m_mutex };
    std::size_t erasedElements = m_dictionary.erase(key);
    return erasedElements != 0;
}

int Database::Increment(const std::string &key)
{
    std::scoped_lock lock{ m_mutex };
    if (!m_dictionary.contains(key))
        return -1;

    try
    {
        std::size_t pos{};
        int number = std::stoi(m_dictionary[key], &pos);
        if (pos != m_dictionary[key].size())
            return -2;

        if (number == INT32_MAX)
            return -4;

        ++number;
        m_dictionary[key] = std::to_string(number);
    }
    catch ([[maybe_unused]] std::invalid_argument const& e)
    {
        return -2;
    }
    catch ([[maybe_unused]] std::out_of_range const& e)
    {
        return -3;
    }

    return 0;
}
