#pragma once

#include <string>
#include <string_view>

class Database;

namespace TcpConnection
{
    void HandleClient(Database& db, int clientFileDescriptor);

    int HandleError(int fileDescriptor, const char* str);

    // Returns -1 if failed, and outResponse contains error message
    // Returns 0 if success, and no output for the client
    // Returns 1 if success, and outResponse contains output for the client
    int RunCommand(Database& db, const std::string& command, std::string& outResponse);

    constexpr std::string_view SET_COMMAND = "SET";
    constexpr std::string_view GET_COMMAND = "GET";
    constexpr std::string_view DELETE_COMMAND = "DEL";
    constexpr std::string_view INCREMENT_COMMAND = "INC";

    // Messages bellow are sent back to the user via
    // ssize_t send(int socket, const void *buffer, size_t length, int flags);
    // hence, they need to have \n at the end of the message

    constexpr std::string_view UNKNOWN_COMMAND = "Unknown command!\n";
    constexpr std::string_view WRONG_COMMAND_ARGUMENT_COUNT = "Command contains too much arguments!\n";
    constexpr std::string_view EMPTY_COMMAND = "Command is empty!\n";
    constexpr std::string_view COMMAND_LENGTH_ERR = "Command is too long. Max length is 64 characters!\n";
    constexpr std::string_view SET_COMMAND_ARGUMENT_COUNT = "SET command contains wrong number of arguments!\n";
    constexpr std::string_view GET_COMMAND_ARGUMENT_COUNT = "GET command contains wrong number of arguments!\n";
    constexpr std::string_view DEL_COMMAND_ARGUMENT_COUNT = "DEL command contains wrong number of arguments!\n";
    constexpr std::string_view INC_COMMAND_ARGUMENT_COUNT = "INC command contains wrong number of arguments!\n";

    constexpr std::string_view NO_RECORD_FOR_GIVEN_KEY = "Record for given key does not exist!\n";
    constexpr std::string_view INC_invalid_argument = "Incrementing failed! Exception: invalid_argument!\n";
    constexpr std::string_view INC_out_of_range = "Incrementing failed! Exception: out_of_range!\n";
    constexpr std::string_view INC_INT32_MAX = "Incrementing failed! Number hit INT32_MAX!\n";

    constexpr std::string_view SUCCESS = "Success\n";

    // Other  constants

    constexpr int COMMAND_MAX_LENGTH = 64;
}
