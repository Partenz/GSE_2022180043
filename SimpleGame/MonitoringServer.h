#pragma once
#include <memory>
#include <string>

// Only immutable JSON crosses from the game thread to the HTTP worker.
class MonitoringServer
{
public:

    MonitoringServer();
    ~MonitoringServer();
    MonitoringServer(const MonitoringServer&) = delete;
    MonitoringServer& operator=(const MonitoringServer&) = delete;
    bool Start();
    void Publish(std::string json);
    void Stop();

private:

    struct Impl;
    std::unique_ptr<Impl> m_Impl;
};
