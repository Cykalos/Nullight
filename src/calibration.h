#pragma once
#include "output.h"
#include <thread>
#include <mutex>
#include <condition_variable>
namespace nl {
// Only this worker owns the connection. UI edits never wait for a serial write.
class LayoutOutput {
    std::mutex mutex_;
    std::condition_variable changed_;
    std::jthread worker_;
    Config config_;
    int selected_=0,style_=0;
    bool identify_=true;
    uint64_t revision_=0;
    std::wstring status_=L"Test arrêté. Aucun envoi aux LED.";
public:
    ~LayoutOutput(){stop();}
    void start(const Config& config,int selected,bool identify,int style);
    void update(const Config& config,int selected,bool identify,int style);
    void stop();
    std::wstring status();
};
}
