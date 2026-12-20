#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
// NOLINTNEXTLINE(modernize-deprecated-headers)
#include <signal.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>

#include <TcpConnection.hpp>
#include <TcpServer.hpp>
#include <TaskQueue.hpp>
#include <ThreadPool.hpp>
#include <Logger.hpp>

#include "Database.hpp"

//
// Docs from
// https://pubs.opengroup.org/onlinepubs/9799919799/
//

namespace
{
    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
    std::sig_atomic_t stopRequested = 0;

    void OnSignal(int /*unused*/)
    {
        stopRequested = 1;
    }
}

int main()
{
    sockaddr_in address{};
    const int fileDescriptor = TcpServer::Create(address);
    if (fileDescriptor < 0)
        return fileDescriptor;

    struct sigaction action{};
    action.sa_handler = OnSignal;
    sigaction(SIGINT, &action, nullptr);
    sigaction(SIGTERM, &action, nullptr);

    Database db{};
    TaskQueue taskQueue{};
    ThreadPool threadPool{ taskQueue, db };

    Logger::LogSuccess("Server started successfully!");

    while (true)
    {
        //
        // accept - accept a new connection on a socket
        //
        // Return - Upon successful completion, accept() and accept4() shall return the non-negative file descriptor of the accepted socket.
        // Otherwise, -1 shall be returned, errno shall be set to indicate the error, and any object pointed to by address_len shall remain unchanged.
        //
        socklen_t addressLength = sizeof(address);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        const int socketFileDescriptor = accept(fileDescriptor, reinterpret_cast<sockaddr*>(&address), &addressLength);
        if (socketFileDescriptor < 0)
        {
            if (errno == EINTR && stopRequested != 0)
            {
#ifdef LOGS
                Logger::LogInformation("Server terminated!\n");
#endif
                break;
            }

            return TcpConnection::HandleError(fileDescriptor, "accept");
        }

        //
        // setsockopt -  set the socket options
        //
        // Returns - Upon successful completion, setsockopt() shall return 0.
        // Otherwise, -1 shall be returned and errno set to indicate the error.
        //
        int enable = 1;
        const int socketOptionRes = setsockopt(socketFileDescriptor, IPPROTO_TCP, TCP_NODELAY, &enable, sizeof(enable));
        if (socketOptionRes < 0)
        {
            close(socketFileDescriptor);
            return TcpConnection::HandleError(fileDescriptor, "setsockopt");
        }

        taskQueue.Push(socketFileDescriptor);
    }
}
