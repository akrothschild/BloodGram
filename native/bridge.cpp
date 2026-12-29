#define NOMINMAX
#include <windows.h>
#include <dshow.h>
#include <windowsx.h>
#include <shlobj.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <thread>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <deque>
#include <vector>
#include <string>
#include <map>
#include <memory>
#include <filesystem>
#include <algorithm>
#include <ctime>
#include "qrcodegen.h"
using namespace std;
namespace fs=std::filesystem;
using i64=long long;
#define API extern "C" __declspec(dllexport)
static string output;
static wstring wide(const string&s){
 int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);
 wstring b(n,0); MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),b.data(),n); return b;
}
static string utf(const wstring&s){
 int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,nullptr,nullptr);
 string b(n,0); WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),b.data(),n,nullptr,nullptr);return b;
}
static void wipe(string&s){SecureZeroMemory(s.data(),s.size());s.clear();}
API size_t bg_read(char*b,size_t n){
 n=min(n,output.size());memcpy(b,output.data(),n);wipe(output);return n;
}
static int (*createClient)();
static void (*sendJson)(int,const char*);
static const char* (*receiveJson)(double);
static const char* (*executeJson)(const char*);
static bool load(){
 SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);
 auto dll=fs::path(path).parent_path()/L"tdjson.dll";
 auto h=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!h)return false;
 createClient=(decltype(createClient))GetProcAddress(h,"td_create_client_id");
 sendJson=(decltype(sendJson))GetProcAddress(h,"td_send");
 receiveJson=(decltype(receiveJson))GetProcAddress(h,"td_receive");
 executeJson=(decltype(executeJson))GetProcAddress(h,"td_execute");
 if(!createClient||!sendJson||!receiveJson||!executeJson)return false;
 executeJson(R"({"@type":"setLogStream","log_stream":{"@type":"logStreamEmpty"}})");
 return true;
}
static HWND win,inputs[3];
static HANDLE wake=CreateEventW(nullptr,TRUE,FALSE,nullptr);
static mutex guard;
static deque<string> packets;
static condition_variable room;
static atomic<bool> stopWorker=false;
static thread worker;
static int clientId;
static void start(){
 clientId=createClient();stopWorker=false;
 worker=thread([]{
  while(!stopWorker){
   if(auto p=receiveJson(0.25)){
    string data(p);
    unique_lock<mutex> lock(guard);
    room.wait(lock,[]{return packets.size()<512||stopWorker;});
    if(stopWorker)break;
    packets.push_back(move(data));SetEvent(wake);
   }
  }
 });
 sendJson(clientId,R"({"@type":"getAuthorizationState","@extra":"initial"})");
}
static void finish(){
 if(!worker.joinable())return;
 {lock_guard<mutex> l(guard);stopWorker=true;}
 room.notify_one();worker.join();
 lock_guard<mutex> l(guard);packets.clear();ResetEvent(wake);
}
static fs::path home;
static bool profile(){
 PWSTR p=nullptr;
 if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&p)))return false;
 home=fs::path(p)/L"BloodGram";CoTaskMemFree(p);fs::create_directories(home);return true;
}
static string protect(string&data,bool decode){
 DATA_BLOB a={(DWORD)data.size(),(BYTE*)data.data()},b={};
 if(!(decode?CryptUnprotectData(&a,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&b):
 CryptProtectData(&a,L"BloodGram",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&b)))return {};
 string out((char*)b.pbData,b.cbData);SecureZeroMemory(b.pbData,b.cbData);LocalFree(b.pbData);return out;
}
static string readVault(const wchar_t*name){
 HANDLE h=CreateFileW((home/name).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
 if(h==INVALID_HANDLE_VALUE)return {};
 string data(8192,0);DWORD n=0;bool ok=ReadFile(h,data.data(),8192,&n,nullptr);CloseHandle(h);
 if(!ok||!n||n>=8192)return {};
 data.resize(n);return protect(data,true);
}
static bool storeVault(const wchar_t*name,string&value){
 auto data=protect(value,false);if(data.empty())return false;
 auto tmp=home/L"write.tmp";
 HANDLE h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(h==INVALID_HANDLE_VALUE)return false;
 DWORD n=0;bool ok=WriteFile(h,data.data(),(DWORD)data.size(),&n,nullptr)&&n==data.size()&&FlushFileBuffers(h);CloseHandle(h);
 return ok&&MoveFileExW(tmp.c_str(),(home/name).c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
static bool parameters(string* testPacket=nullptr){
 auto cfg=readVault(L"app.bin");if(cfg.empty())return false;
 auto key=readVault(L"key.bin");
 if(key.empty()){
  if(fs::exists(home/L"key.bin")||fs::exists(home/L"db"))return false;
  BYTE buf[32];if(BCryptGenRandom(nullptr,buf,32,BCRYPT_USE_SYSTEM_PREFERRED_RNG))return false;
  char b[64];DWORD n=64;
  if(!CryptBinaryToStringA(buf,32,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,b,&n))return false;
  key=b;SecureZeroMemory(buf,32);SecureZeroMemory(b,64);if(!storeVault(L"key.bin",key))return false;
 }
 string dir=utf(home.generic_wstring());
 auto data=R"({"@type":"setTdlibParameters","@extra":"setup","database_directory":")"+dir+
 R"(/db","files_directory":")"+dir+R"(/files","database_encryption_key":")"+key+
 R"(","use_file_database":true,"use_chat_info_database":true,"use_message_database":true,"system_language_code":"en","device_model":"Windows PC","system_version":"Windows x64","application_version":"BloodGram 0.5.0",)"+cfg+"}";
 if(testPacket)*testPacket=data;else sendJson(clientId,data.c_str());wipe(key);wipe(cfg);wipe(data);return true;
}
static bool vaultTest(){
 if(clientId||!home.empty())return false;
 string a="test-only";auto b=protect(a,false);if(b.empty()||b==a||protect(b,true)!=a)return false;
 b.resize(b.size()/2);if(!protect(b,true).empty())return false;
 // Isolated fixture. No client is started and no profile directory is opened.
 auto before=home;
 home=fs::temp_directory_path()/(L"vault-test-"+to_wstring(GetCurrentProcessId())+L"-"+to_wstring(GetTickCount64()));
 if(!fs::create_directory(home))return false;
 string config=R"("api_id":42,"api_hash":"test-only")",one,two;
 bool ok=storeVault(L"app.bin",config)&&parameters(&one)&&parameters(&two)&&one==two;
 string bad="";
 ok=ok&&storeVault(L"key.bin",bad)&&!parameters(&two);
 fs::remove(home/L"key.bin");fs::remove(home/L"app.bin");fs::remove(home);home=before;
 return ok;
}
#include "window.inc"
API i64 bg_call(int op,i64 arg,const char*data,size_t n){
 try{
 if(!op)return output.size();
 string s(n?data:"",n);
 if(op>=40&&op<50)return audioOp(op,arg,s);
 if(op>=70)return actionOp(op,arg,s);
 if(op>=50)return mediaOp(op,arg,s);
 switch(op){
 case 1:return load();
 case 2:{auto p=executeJson(s.c_str());output=p?p:"";return !!p;}
 case 3:{bool ok=profile()&&storeVault(L"app.bin",s);wipe(s);return ok;}
 case 4:if(!worker.joinable())start();return clientId;
 case 5:return parameters();
 case 6:if(worker.joinable())sendJson(clientId,s.c_str());else if(headless)output=s;wipe(s);return 1;
 case 7:{lock_guard<mutex> l(guard);if(packets.empty())return 0;
 output=move(packets.front());packets.pop_front();room.notify_one();if(packets.empty())ResetEvent(wake);return 1;}
 case 8:finish();return 1;
 case 9:return vaultTest();
 case 30:if(!profile()||!fs::exists(home/L"app.bin"))return 0;return readVault(L"app.bin").empty()?-1:1;
 default:return windowOp(op,arg,s);
 }
 }catch(...){return 0;}
}




