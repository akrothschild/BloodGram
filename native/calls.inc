#include "ntgcalls.h"
#include "json.hpp"
using Json=nlohmann::json;

static vector<uint8_t> unbase(const string& s){
 DWORD len=0;
 if(!CryptStringToBinaryA(s.c_str(),0,CRYPT_STRING_BASE64,nullptr,&len,nullptr,nullptr))return {};
 vector<uint8_t> bytes(len);
 if(!CryptStringToBinaryA(s.c_str(),0,CRYPT_STRING_BASE64,bytes.data(),&len,nullptr,nullptr))return {};
 return bytes;
}
static string base64(const uint8_t* data,size_t n){
 DWORD len=0;
 if(!CryptBinaryToStringA(data,(DWORD)n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,nullptr,&len))return {};
 string b(len,0);CryptBinaryToStringA(data,(DWORD)n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,b.data(),&len);
 b.resize(len);return b;
}
static bool protocol(){
 static HMODULE voiceDll=LoadLibraryExW(L"ntgcalls.dll",nullptr,LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!voiceDll)return false;
 ntg_protocol p{};
 if(ntg_get_protocol(&p)!=NTG_OK)return false;
 vector<string> versions;
 for(size_t i=0;i<p.library_versions_len;i++)versions.emplace_back(p.library_versions[i]);
 // Prefer Telegram relay endpoints for personal calls.
 output=Json{{"@type","callProtocol"},{"min_layer",p.min_layer},{"max_layer",p.max_layer},
  {"udp_p2p",false},{"udp_reflector",p.udp_reflector},{"library_versions",versions}}.dump();
 ntg_protocol_free(&p);return !versions.empty();
}
static atomic<int> activeCall=0;
static atomic<int> voiceState=0;
static atomic<i64> peer=0;
static atomic<bool> muted=false;
static thread voiceThread;
static mutex voiceLock;
static condition_variable voiceReady;
static deque<string> incoming;
static void stateChanged(ntg_instance*,i64 uid,ntg_connection_info state,void*){
 if(uid!=peer||!activeCall)return;
 if(state.state==NTG_CONNECTION_STATE_CONNECTED)voiceState=2;
 if(state.state==NTG_CONNECTION_STATE_FAILED||state.state==NTG_CONNECTION_STATE_TIMEOUT||state.state==NTG_CONNECTION_STATE_CLOSED)voiceState=-1;
 PostMessageW(win,WM_APP+2,0,0);
}
static void outgoingSignal(ntg_instance*,i64 uid,const uint8_t* data,size_t n,void*){
 auto id=activeCall.load();
 if(id&&uid==peer&&n){
  auto packet=Json{{"@type","sendCallSignalingData"},{"call_id",id},{"data",base64(data,n)},{"@extra","signal"}}.dump();
  sendJson(clientId,packet.c_str());
 }
}
static bool connectAudio(ntg_instance* engine,Json& call){
 auto uid=call.at("user_id").get<i64>();auto& state=call.at("state");
 auto key=unbase(state.at("encryption_key"));
 if(key.size()!=256||!activeCall)return false;
 if(ntg_create_p2p_call(engine,uid)!=NTG_OK)return false;
 auto code=ntg_skip_exchange(engine,uid,key.data(),key.size(),call.at("is_outgoing"));
 SecureZeroMemory(key.data(),key.size());if(code!=NTG_OK)return false;
 vector<ntg_rtc_server> servers;deque<string> strings;deque<vector<uint8_t>> tags;
 auto str=[&](string v){strings.emplace_back(move(v));return strings.back().data();};
 for(auto& row:state.at("servers")){
  ntg_rtc_server r{};auto& type=row.at("type");
  r.id=stoull(row.at("id").get<string>());r.ipv4=str(row.value("ip_address",""));r.ipv6=str(row.value("ipv6_address",""));r.port=row.at("port");
  r.username=str(type.value("username",""));r.password=str(type.value("password",""));
  r.turn=type.value("supports_turn",false);r.stun=type.value("supports_stun",false);r.tcp=type.value("is_tcp",false);
  if(type.contains("peer_tag")){
   tags.push_back(unbase(type.at("peer_tag")));r.peer_tag=tags.back().data();r.peer_tag_len=tags.back().size();
  }
  servers.push_back(r);
 }
 vector<const char*> versions;
 for(auto& v:state.at("protocol").at("library_versions"))versions.push_back(str(v.get<string>()));
 if(servers.empty()||versions.empty()||!activeCall)return false;
 ntg_media_devices devices{};
 if(ntg_get_media_devices(&devices)!=NTG_OK)return false;
 bool ok=false;
 if(devices.microphone_len&&devices.speaker_len&&activeCall){
  ntg_audio_description mic{NTG_MEDIA_SOURCE_DEVICE,48000,1,devices.microphone[0].metadata,false};
  ntg_audio_description spk{NTG_MEDIA_SOURCE_DEVICE,48000,2,devices.speaker[0].metadata,false};
  ntg_media_description capture{},playback{};capture.microphone=&mic;playback.speaker=&spk;
  ok=ntg_set_stream_sources(engine,uid,NTG_STREAM_MODE_CAPTURE,capture)==NTG_OK&&activeCall&&
    ntg_set_stream_sources(engine,uid,NTG_STREAM_MODE_PLAYBACK,playback)==NTG_OK;
 }
 ntg_media_devices_free(&devices);
 return ok&&activeCall&&ntg_connect_p2p(engine,uid,servers.data(),servers.size(),versions.data(),versions.size(),false,state.value("custom_parameters","").c_str())==NTG_OK;
}
static void voiceLoop(string raw){
 auto engine=ntg_instance_create();auto uid=peer.load();
 try{
  if(!engine)throw 1;
  ntg_on_connection_change_callback(engine,stateChanged,nullptr);
  ntg_on_signaling_data_callback(engine,outgoingSignal,nullptr);
  auto call=Json::parse(raw).at("call");wipe(raw);
  if(!connectAudio(engine,call))throw 1;
  call.clear();
  bool silence=false;
  while(activeCall&&voiceState>=0){
   unique_lock<mutex> l(voiceLock);
   voiceReady.wait_for(l,chrono::milliseconds(300),[&]{return !activeCall||!incoming.empty()||silence!=muted;});
   deque<string> batch;batch.swap(incoming);l.unlock();
   if(!activeCall)break;
   if(silence!=muted){
    bool changed=false;silence=muted;
    if((silence?ntg_mute(engine,uid,&changed):ntg_unmute(engine,uid,&changed))!=NTG_OK)throw 1;
   }
   for(auto& msg:batch){
    auto bytes=unbase(msg);if(!bytes.empty())ntg_send_signaling_data(engine,uid,bytes.data(),bytes.size());
   }
  }
 }catch(...){if(activeCall){voiceState=-1;PostMessageW(win,WM_APP+2,0,0);}}
 if(engine){ntg_stop(engine,uid);ntg_instance_destroy(engine);}
}
static void endAudio(){
 activeCall=0;voiceReady.notify_one();
 if(voiceThread.joinable())voiceThread.join();
 lock_guard<mutex> l(voiceLock);incoming.clear();muted=false;peer=0;voiceState=0;
}
static i64 audioOp(int op,i64 arg,const string&s){
 switch(op){
 case 40:return protocol();
 case 41:{
  if(headless||!arg||voiceThread.joinable())return 0;
  auto c=Json::parse(s).at("call");if(c.at("id")!=arg)return 0;
  peer=c.at("user_id").get<i64>();activeCall=(int)arg;voiceState=1;
  voiceThread=thread(voiceLoop,s);return 1;
 }
 case 42:{lock_guard<mutex> l(voiceLock);if(incoming.size()<256)incoming.push_back(s);voiceReady.notify_one();return 1;}
 case 43:endAudio();return 1;
 case 44:muted=arg!=0;voiceReady.notify_one();return 1;
 case 45:return voiceState;
 case 46:return !headless&&MessageBoxW(win,(L"Start a voice call with "+wide(s)+L"? This uses your microphone and speakers.").c_str(),L"BloodGram",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)==IDYES;
 }
 return 0;
}


