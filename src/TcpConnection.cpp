#include <TcpConnection.hpp>

#include <cstddef>
#include <sstream>
#include <string>
#include <string_view>
#include <optional>
#include <utility>
#include <vector>

#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <Logger.hpp>
#include <Database.hpp>

namespace
{
    void Close(const int fileDescriptor)
    {
        //
        // close - close a file descriptor
        //
        // Return - Upon successful completion, 0 shall be returned;
        // otherwise, -1 shall be returned and errno set to indicate the error.
        //
        const int closeResult = close(fileDescriptor);
#ifdef LOGS
        if (closeResult < 0)
            Logger::LogError("close");
#endif
    }

    int SendResponse(const int fileDescriptor, const std::string_view& responseMessage)
    {
        //
        // send - send a message on a socket
        //
        // MSG_NOSIGNAL - Requests not to send the SIGPIPE signal if an attempt to send is made on a
        // stream-oriented socket that is no longer connected. The [EPIPE] error shall still be returned.
        //
        // Return - Upon successful completion, send() shall return the number of bytes sent.
        // Otherwise, -1 shall be returned and errno set to indicate the error.
        //
        const std::size_t successfulResLen = responseMessage.size();
        const ssize_t sendResult = send(fileDescriptor, responseMessage.data(), successfulResLen, MSG_NOSIGNAL);
        if (sendResult < 0)
        {
            TcpConnection::HandleError(fileDescriptor, "send");
            return -1;
        }

        if (std::cmp_less(sendResult, successfulResLen))
        {
#ifdef LOGS
            Logger::LogError("send: partial write, sent {} of {} bytes\n", sendResult, successfulResLen);
#endif
            Close(fileDescriptor);
            return -1;
        }

        return 0;
    }
}

namespace TcpConnection
{
    void HandleClient(Database& db, const int clientFileDescriptor)
    {
        bool discardState = false;

        while (true)
        {
            //
            // recv - receive a message from a connected socket
            //
            // Return - Upon successful completion, recv() shall return the length of the message in bytes.
            // If no messages are available to be received and the peer has performed an orderly shutdown, recv() shall return 0.
            // Otherwise, -1 shall be returned and errno set to indicate the error.
            //
            constexpr std::size_t bufferSize {256};
            std::string buffer{};
            buffer.resize(bufferSize);
            std::string message{};
            std::string command{};
            message.reserve(bufferSize);
            while (true)
            {
                const ssize_t receiveResult = recv(clientFileDescriptor, buffer.data(), buffer.size(), 0);
                if (receiveResult < 0)
                {
                    HandleError(clientFileDescriptor, "recv");
                    return;
                }

                if (receiveResult == 0)
                {
#ifdef LOGS
                    Logger::LogSuccess("Client disconnected\n");
#endif
                    Close(clientFileDescriptor);
                    return;
                }

                message.append(buffer.data(), static_cast<std::size_t>(receiveResult));

                std::size_t pos = message.find('\n');
                // No new line character
                if (pos == std::string::npos)
                {
                    // If discard state - dont append command.
                    if (discardState)
                    {
                        message.clear();
                        continue;
                    }

                    // If message is too big - set discard state, and don't append command
                    if (message.size() > COMMAND_MAX_LENGTH)
                    {
                        discardState = true;
                        message.clear();
                        continue;
                    }
#ifdef LOGS
                    Logger::LogInformation("Partial message: {}\n", message);
#endif
                    command.append(message);
                    message.clear();
                    // If command is too big - set discard state, and clear the command
                    if (command.size() > COMMAND_MAX_LENGTH)
                    {
                        discardState = true;
                        command.clear();
                    }

                    continue;
                }

                // New line character
                while (pos != std::string::npos)
                {
                    if (!discardState)
                        command.append(message.substr(0, pos));

                    message.erase(0, pos + 1);

                    // Discard state - nothing will run
                    if (discardState)
                    {
                        if (SendResponse(clientFileDescriptor, COMMAND_LENGTH_ERR) < 0)
                            return;

                        if (!command.empty())
                            command.clear();

                        pos = message.find('\n');
                        discardState = false;
                        continue;
                    }

                    std::string outResponse;
                    int result = RunCommand(db, command, outResponse);

                    // Don't close the file descriptor if SendResponse returns -1 (failure)
                    // SendResponse have implemented error handling and connection closing
                    if (result == -1)
                    {
#ifdef LOGS
                        Logger::LogError("Command '{}' not executed successfully\n", command);
                        Logger::LogError("{}", outResponse);
#endif
                        if (SendResponse(clientFileDescriptor, outResponse) < 0)
                            return;
                    }
                    else if (result == 0)
                    {
#ifdef LOGS
                        Logger::LogMessage("Command '{}' executed successfully\n", command);
#endif
                        if (SendResponse(clientFileDescriptor, SUCCESS) < 0)
                            return;
                    }
                    else
                    {
#ifdef LOGS
                        Logger::LogMessage("Command '{}' executed successfully\n", command);
#endif
                        if (SendResponse(clientFileDescriptor, outResponse) < 0)
                            return;
                    }

                    command.clear();

                    if (message.empty())
                        break;

                    pos = message.find('\n');
                }

                if (!message.empty())
                    continue;

                break;
            }
        }
    }

    int HandleError(const int fileDescriptor, const char* str)
    {
#ifdef LOGS
        Logger::LogError(str);
#endif
        Close(fileDescriptor);
        return -1;
    }

    int RunCommand(Database& db, const std::string& command, std::string& outResponse)
    {
        if (command.empty())
        {
            outResponse = EMPTY_COMMAND;
            return -1;
        }

        if (command.size() > COMMAND_MAX_LENGTH)
        {
            outResponse = COMMAND_LENGTH_ERR;
            return -1;
        }

        std::istringstream iss(command);
        std::vector<std::string> words;

        std::string word;
        while (iss >> word)
            words.push_back(word);

        // Available commands:
        // SET - set value for specific key. If entry does not exist, create one
        // GET - get value for specific key. If entry does not exist, return error
        // DEL - deletes the entry for specific key. If entry does not exist, return error
        // INC - increment value for specific key. If entry does not exist, of value is not a number type, return error
        //
        // Example of command use:
        // SET key value
        // GET key
        // DEL key
        // INC key

        // No command is made out of more than 3 words
        if (words.size() > 3)
        {
            outResponse = WRONG_COMMAND_ARGUMENT_COUNT;
            return -1;
        }

        if (words.empty())
        {
            outResponse = EMPTY_COMMAND;
            return -1;
        }

        if (words.at(0) == SET_COMMAND)
        {
            if (words.size() != 3)
            {
                outResponse = SET_COMMAND_ARGUMENT_COUNT;
                return -1;
            }

            db.Set(words.at(1), words.at(2));
            return 0;
        }

        if (words.at(0) == GET_COMMAND)
        {
            if (words.size() != 2)
            {
                outResponse = GET_COMMAND_ARGUMENT_COUNT;
                return -1;
            }

            const std::optional<std::string> result = db.Get(words.at(1));
            if (!result.has_value())
            {
                outResponse = NO_RECORD_FOR_GIVEN_KEY;
                return -1;
            }

            outResponse = result.value() + '\n';
            return 1;
        }

        if (words.at(0) == DELETE_COMMAND)
        {
            if (words.size() != 2)
            {
                outResponse = DEL_COMMAND_ARGUMENT_COUNT;
                return -1;
            }

            bool result = db.Delete(words.at(1));
            if (!result)
            {
                outResponse = NO_RECORD_FOR_GIVEN_KEY;
                return -1;
            }

            return 0;
        }

        if (words.at(0) == INCREMENT_COMMAND)
        {
            if (words.size() != 2)
            {
                outResponse = INC_COMMAND_ARGUMENT_COUNT;
                return -1;
            }

            const int result = db.Increment(words.at(1));

            if (result == -1)
            {
                outResponse = NO_RECORD_FOR_GIVEN_KEY;
                return -1;
            }

            if (result == -2)
            {
                outResponse = INC_invalid_argument;
                return -1;
            }

            if (result == -3)
            {
                outResponse = INC_out_of_range;
                return -1;
            }

            if (result == -4)
            {
                outResponse = INC_INT32_MAX;
                return -1;
            }

            return 0;
        }

        // Unknown command
        outResponse = UNKNOWN_COMMAND;
        return -1;
    }
}
