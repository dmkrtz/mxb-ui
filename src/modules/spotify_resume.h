#pragma once
#include <string>
#include <cctype>
#include <cstdlib>
#include <algorithm>
namespace spotify_resume {
// Extract a direct object member, skipping nested objects and escaped strings.
inline std::string field(const std::string& s,const std::string& key) {
    size_t i=s.find('{');if(i==std::string::npos)return {}; ++i;
    auto space=[&]{while(i<s.size()&&std::isspace((unsigned char)s[i]))++i;};
    auto quoted=[&]{++i;while(i<s.size()){if(s[i]=='\\'){i+=2;continue;}if(s[i++]=='"')break;}};
    while(i<s.size()) {
        space();if(i>=s.size()||s[i]!='"')return {};
        size_t k=++i;while(i<s.size()&&s[i]!='"'){if(s[i]=='\\')++i;++i;}
        const auto name=s.substr(k,i-k);++i;space();if(i>=s.size()||s[i++]!=':')return {};space();
        const size_t start=i;
        if(i<s.size()&&s[i]=='"')quoted();
        else if(i<s.size()&&(s[i]=='{'||s[i]=='[')) {
            int depth=0;do {if(s[i]=='"'){quoted();continue;}if(s[i]=='{'||s[i]=='[')++depth;
                if(s[i]=='}'||s[i]==']')--depth;++i;}while(i<s.size()&&depth);
        } else while(i<s.size()&&s[i]!=','&&s[i]!='}')++i;
        auto v=s.substr(start,i-start);while(!v.empty()&&std::isspace((unsigned char)v.back()))v.pop_back();
        if(name==key)return v;
        space();if(i>=s.size()||s[i++]!=',')return {};
    }
    return {};
}
inline std::string text(const std::string& s,const std::string& key){auto v=field(s,key);return v.size()>=2&&v.front()=='"'?v.substr(1,v.size()-2):std::string();}
struct State {
    std::string context,track,device,repeat;
    int position=0,volume=-1;
    bool shuffle=false;
    bool valid()const{return track.rfind("spotify:track:",0)==0&&!device.empty();}
    std::string body()const{
        std::string b="{";
        if(context.rfind("spotify:playlist:",0)==0||context.rfind("spotify:album:",0)==0)
            b+="\"context_uri\":\""+context+"\",\"offset\":{\"uri\":\""+track+"\"},";
        else b+="\"uris\":[\""+track+"\"],";
        return b+"\"position_ms\":"+std::to_string(position)+"}";
    }
};
inline State parse(const std::string& json){
    State s;s.track=text(field(json,"item"),"uri");s.context=text(field(json,"context"),"uri");
    const auto d=field(json,"device");s.device=text(d,"id");s.repeat=text(json,"repeat_state");
    const auto pos=field(json,"progress_ms"),vol=field(d,"volume_percent");
    s.position=std::max(0,atoi(pos.c_str()));if(!vol.empty()&&vol!="null")s.volume=atoi(vol.c_str());
    s.shuffle=field(json,"shuffle_state")=="true";return s;
}
inline bool canCapture(int status,const std::string& json){return status==200&&parse(json).valid();}
// Never load a track until mute is confirmed, and never return success until
// the restored track is confirmed paused. Callers may restore volume only then.
template<class Put,class Muted,class Current,class Wait>
bool stageSilently(const State& saved,const std::string& device,Put put,Muted muted,Current current,Wait wait){
    if(saved.volume<0||saved.volume>100||!put("/me/player/volume?volume_percent=0&"+device,""))return false;
    bool silent=false;
    for(int i=0;i<6&&!silent;++i){wait();silent=muted();}
    if(!silent)return false;
    const bool started=put("/me/player/play?"+device,saved.body());
    // Even an unsuccessful HTTP response can be ambiguous: always request pause.
    bool paused=false;
    for(int i=0;i<8&&!paused;++i){
        put("/me/player/pause?"+device,"");wait();
        const auto json=current();const auto actual=parse(json);
        paused=actual.track==saved.track&&actual.device==saved.device&&field(json,"is_playing")=="false";
    }
    return started&&paused;
}
}
