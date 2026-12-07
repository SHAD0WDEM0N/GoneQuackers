// Explicit player-requested Windows updates. Never publishes project releases.
#pragma once
#include <string>
namespace dq::launcher_updates {
enum class Phase {Idle,Checking,Available,Downloading,Ready,Installing,UpToDate,Error};
struct State {Phase phase=Phase::Idle;std::string message,version;bool prerelease=false;};
#ifdef _WIN32
int command_line(int argc,char** argv,const std::string& current);
void initialize(const std::string& current);
void check();
void download();
std::string install();
void cancel();
void shutdown();
State state();
bool busy();
#else
inline int command_line(int,char**,const std::string&){return -1;}
inline void initialize(const std::string&){}
inline void check(){}
inline void download(){}
inline std::string install(){return "In-place updates are available on Windows.";}
inline void cancel(){}
inline void shutdown(){}
inline State state(){return {};}
inline bool busy(){return false;}
#endif
}
