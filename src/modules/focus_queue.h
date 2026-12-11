#pragma once
#include <atomic>
#include <mutex>
#include <optional>
#include <string>
struct FocusRequest {std::string part;int group;};
class FocusQueue {
    std::mutex mx;
    std::optional<FocusRequest> pending;
public:
    std::atomic<bool> busy{false};
    std::optional<FocusRequest> submit(std::string part,int group){
        std::lock_guard<std::mutex> lock(mx);
        FocusRequest request{std::move(part),group};
        if(busy){pending=std::move(request);return {};}
        busy=true;return request;
    }
    std::optional<FocusRequest> next(){
        std::lock_guard<std::mutex> lock(mx);
        auto result=std::move(pending);pending.reset();
        if(!result)busy=false;
        return result;
    }
};
