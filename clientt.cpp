#pragma comment(lib, "ws2_32.lib")

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <windows.h>
#include <thread>
#include <fmt/core.h>
#include <fmt/color.h>

#define PORT 8080

void receive(const SOCKET connectSocket) {
    char messageBuffer[1024];
    int bytesReceived;
    while (true) {
        bytesReceived = recv(connectSocket, messageBuffer, sizeof(messageBuffer), 0);
        if (bytesReceived > 0) {
            messageBuffer[bytesReceived] = '\0';
            fmt::print(fmt::fg(fmt::color::cyan), "\n{}", messageBuffer);
        }
        else {
            fmt::print(fmt::fg(fmt::color::orange) | fmt::emphasis::bold, "\nServer close the connection");
            exit(0);
        }
    }
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        fmt::print(fmt::fg(fmt::color::red), "WSAStartup failed with error: {}", wsaData.wVersion);
		WSACleanup();
        return 1;
    }

    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client == INVALID_SOCKET) {
        fmt::print(fmt::fg(fmt::color::red), "socket failed: {}\n", WSAGetLastError());
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    if (connect(client, (sockaddr*)&serverAddr, sizeof(serverAddr)) != 0) {
        fmt::print(fmt::fg(fmt::color::red), "connect() failed: {}\n", WSAGetLastError());
        closesocket(client);
        WSACleanup();
        return 1;
    }

    fmt::print(fmt::fg(fmt::color::green), "Connected\n");

    constexpr int MAX_ATTEMPTS = 3;
    std::string username;
    int attempts = MAX_ATTEMPTS;
    bool authenticated = false;

    while (attempts > 0) {
        if (username.empty()) {
            fmt::print(fmt::fg(fmt::color::deep_pink), "Name: ");
            std::getline(std::cin, username);
        }
        std::string password;
        fmt::print(fmt::fg(fmt::color::deep_pink), "Password: ");
        std::getline(std::cin, password);

        std::string userInfo = username + ':' + password;
        if (send(client, userInfo.c_str(), (int)userInfo.length(), 0) == SOCKET_ERROR) {
            fmt::print(fmt::fg(fmt::color::red), "send failed: {}\n", WSAGetLastError());
            closesocket(client);
            WSACleanup();
            return 1;
        }

        char buf[1024];
        int n = recv(client, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            fmt::print(fmt::fg(fmt::color::red), "Connection closed during auth\n");
            closesocket(client);
            WSACleanup();
            return 1;
        }
        buf[n] = '\0';
        std::string resp = buf;

        if (resp == "OK") {
            fmt::print(fmt::fg(fmt::color::green) | fmt::emphasis::bold,
                "Signed in as {}\n", username);
            authenticated = true;
            break;
        }
        else if (resp == "REGISTERED") {
            fmt::print(fmt::fg(fmt::color::green) | fmt::emphasis::bold,
                "Registered as {}\n", username);
            authenticated = true;
            break;
        }
        else if (resp.rfind("WRONG:", 0) == 0) {
            attempts = std::stoi(resp.substr(6));
            fmt::print(fmt::fg(fmt::color::orange),
                "Invalid password. {} tries left.\n", attempts);
        }
        else if (resp == "LOCKED") {
            fmt::print(fmt::fg(fmt::color::red) | fmt::emphasis::bold,
                "Too many attempts. Starting over.\n");
            username.clear();
            attempts = MAX_ATTEMPTS;
        }
        else {
            fmt::print(fmt::fg(fmt::color::red), "Auth error: {}\n", resp);
            closesocket(client);
            WSACleanup();
            return 1;
        }
    }

    if (!authenticated) {
        fmt::print(fmt::fg(fmt::color::red), "Authentication failed\n");
        closesocket(client);
        return 1;
    }



    std::thread receiveThread(receive, client);
    receiveThread.detach();

    while (true) {
        std::string message;
        std::getline(std::cin, message);
        if (message.empty()) continue;
        if (send(client, message.c_str(), (int)message.size(), 0) == SOCKET_ERROR) {
            fmt::print(fmt::fg(fmt::color::red), "Send failed: {}\n", WSAGetLastError());
            break;
        }
    }
    closesocket(client);
    return 0;
}