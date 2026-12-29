#include <mmsystem.h>

#pragma comment(lib,"strmiids.lib")
#pragma comment(lib,"oleaut32.lib")
static int popup(const string&);
static atomic<bool> stopCapture=false;
static wstring chooseSource(const GUID& category){
 ICreateDevEnum* dev=nullptr;
 if(FAILED(CoCreateInstance(CLSID_SystemDeviceEnum,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dev))))return {};
 IEnumMoniker* list=nullptr;auto hr=dev->CreateClassEnumerator(category,&list,0);dev->Release();
 if(hr!=S_OK)return {};
 vector<wstring> names;string choices;
 IMoniker* item=nullptr;
 while(list->Next(1,&item,nullptr)==S_OK){
  IPropertyBag* props=nullptr;
  if(SUCCEEDED(item->BindToStorage(nullptr,nullptr,IID_PPV_ARGS(&props)))){
   VARIANT value;VariantInit(&value);
   if(SUCCEEDED(props->Read(L"FriendlyName",&value,nullptr))&&value.vt==VT_BSTR){
    wstring name(value.bstrVal);
    if(!name.empty()&&name.find_first_of(L"\"\n\r:")==wstring::npos){names.push_back(name);choices+=utf(name)+"\n";}
   }
   VariantClear(&value);props->Release();
  }
  item->Release();
 }
 list->Release();
 if(names.empty())return {};
 int id=popup(choices);return id>0&&id<=(int)names.size()?names[id-1]:L"";
}
static wstring recordingInput(){
 HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 auto video=chooseSource(CLSID_VideoInputDeviceCategory);
 auto audio=video.empty()?L"":chooseSource(CLSID_AudioInputDeviceCategory);
 if(SUCCEEDED(init))CoUninitialize();
 if(video.empty()||audio.empty())return {};
 auto prompt=L"Record a video note for up to 60 seconds?\n\nCamera: "+video+L"\nMicrophone: "+audio+L"\n\nThe video is stored locally. Press Send separately to share it.";
 if(MessageBoxW(win,prompt.c_str(),L"Record video note",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return {};
 return L"video="+video+L":audio="+audio;
}
#include <fstream>
static constexpr int edge=224;
using Pixels=vector<uint32_t>;
static mutex mediaGuard;
static condition_variable mediaCV;
static thread previews,playback,converter;
static atomic<bool> mediaExit=false,stopPlaying=false;
static atomic<int> converting=0;
static wstring converted;
static string playing;
static deque<string> toLoad;
static map<string,Pixels> posters;
static deque<string> age;
static Pixels frame;
// Only the UI thread manages slots. Each decoder publishes pixels under mediaGuard.
struct LoopSlot {
 string path;
 Pixels pixels;
 thread worker;
 atomic<bool> cancel{false};
 bool visible=false;
};
static LoopSlot loops[5];
static thread_local LoopSlot* currentLoop=nullptr;
static bool cancelled(){return currentLoop?currentLoop->cancel.load():stopPlaying.load();}
static void publish(const Pixels& pix){
 lock_guard<mutex> l(mediaGuard);
 if(currentLoop)currentLoop->pixels=pix;else frame=pix;
}
static void finishLoops(){
 for(auto& slot:loops){
  if(!slot.visible&&slot.worker.joinable()){
   slot.cancel=true;slot.worker.join();slot.path.clear();slot.pixels.clear();
  }
  slot.visible=false;
 }
}
static void repaintMedia(){PostMessageW(win,WM_APP+2,0,0);}
struct Process {
 HANDLE process=nullptr,pipe=nullptr,control=nullptr;
 bool run(wstring options,bool capture=false){
  wchar_t dir[32768];GetModuleFileNameW(nullptr,dir,32768);
  auto exe=fs::path(dir).parent_path()/L"ffmpeg.exe";
  SECURITY_ATTRIBUTES attr={sizeof attr,nullptr,TRUE};
  HANDLE out=nullptr;
  if(!CreatePipe(&pipe,&out,&attr,0))return false;
  SetHandleInformation(pipe,HANDLE_FLAG_INHERIT,0);
  auto nul=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&attr,OPEN_EXISTING,0,nullptr);
  STARTUPINFOW si={sizeof si};si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=nul;si.hStdError=nul;si.hStdOutput=out;
  HANDLE input=nullptr;
  if(capture){
   if(!CreatePipe(&input,&control,&attr,0)){CloseHandle(nul);CloseHandle(out);return false;}
   SetHandleInformation(control,HANDLE_FLAG_INHERIT,0);si.hStdInput=input;
  }
  PROCESS_INFORMATION info{};
  wstring line=L"ffmpeg.exe -nostdin -loglevel error -threads 2 -filter_threads 1 -protocol_whitelist file,pipe -format_whitelist mov,matroska,webm,gif,image2,webp_pipe,png_pipe,jpeg_pipe,ogg,mp3,wav,avi,flv,apng,webp "+options;
  if(capture)line=L"ffmpeg.exe -stdin -loglevel error -threads 2 -filter_threads 1 -f dshow -rtbufsize 64M "+options;
  BOOL ok=CreateProcessW(exe.c_str(),line.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&info);
  if(input)CloseHandle(input);CloseHandle(out);CloseHandle(nul);if(!ok)return false;
  CloseHandle(info.hThread);process=info.hProcess;return true;
 }
 size_t read(void* buf,size_t n,bool preview){
  DWORD done=0;auto until=GetTickCount64()+10000;
  while(done<n&&!mediaExit&&(preview||!cancelled())&&GetTickCount64()<until){
   DWORD avail=0,k=0;
   if(!PeekNamedPipe(pipe,nullptr,0,nullptr,&avail,nullptr))break;
   if(!avail){if(WaitForSingleObject(process,3)==WAIT_OBJECT_0&&(!PeekNamedPipe(pipe,nullptr,0,nullptr,&avail,nullptr)||!avail))break;continue;}
   if(!ReadFile(pipe,(char*)buf+done,min((DWORD)n-done,avail),&k,nullptr)||!k)break;done+=k;
  }
  return done;
 }
 ~Process(){if(control)CloseHandle(control);if(process){if(WaitForSingleObject(process,0)==WAIT_TIMEOUT)TerminateProcess(process,1);CloseHandle(process);}if(pipe)CloseHandle(pipe);}
};
static bool tgs(const wstring& path,bool preview,Pixels& pix){
 static auto gz=LoadLibraryW(L"libz.dll"),rl=LoadLibraryW(L"rlottie.dll");
 static auto open=(void*(*)(const wchar_t*,const char*))GetProcAddress(gz,"gzopen_w");
 static auto read=(int(*)(void*,void*,unsigned))GetProcAddress(gz,"gzread");
 static auto close=(int(*)(void*))GetProcAddress(gz,"gzclose");
 static auto parse=(void*(*)(const char*,const char*,const char*))GetProcAddress(rl,"lottie_animation_from_data");
 static auto count=(size_t(*)(void*))GetProcAddress(rl,"lottie_animation_get_totalframe");
 static auto rate=(double(*)(void*))GetProcAddress(rl,"lottie_animation_get_framerate");
 static auto render=(void(*)(void*,size_t,uint32_t*,size_t,size_t,size_t))GetProcAddress(rl,"lottie_animation_render");
 static auto release=(void(*)(void*))GetProcAddress(rl,"lottie_animation_destroy");
 if(!open||!read||!close||!parse||!rate||!count||!render||!release)return false;
 auto f=open(path.c_str(),"rb");if(!f)return false;
 vector<char> data(4*1024*1024+1);int n=read(f,data.data(),(unsigned)data.size()-1);close(f);
 if(n<=0||n>=data.size()-1)return false;
 auto doc=Json::parse(data.data(),nullptr,false);if(!doc.is_object())return false;
 if(doc.contains("assets")&&doc["assets"].is_array())for(auto& a:doc["assets"])if(a.contains("p"))return false;
 auto anim=parse(data.data(),utf(path).c_str(),"");if(!anim)return false;
 auto total=min<size_t>(count(anim),600);auto fps=clamp(rate(anim),1.,60.);
 for(int tick=0;tick<(preview?1:120)&&!mediaExit&&(preview||!cancelled())&&total;tick++){
  fill(pix.begin(),pix.end(),0);
  render(anim,(size_t)(tick*fps/20)%total,pix.data(),edge,edge,edge*4);
  if(!preview){publish(pix);repaintMedia();Sleep(50);}
 }
 release(anim);return total>0;
}
static atomic<int> decodedAudio{0};
static void sound(wstring path){
 Process p;if(!p.run(L"-i \""+path+L"\" -vn -ac 1 -ar 48000 -f s16le pipe:1"))return;
 WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,48000,96000,2,16,0};
 HWAVEOUT wave=nullptr;WAVEHDR hdr[5]{};char samples[5][4800];
 for(int i=0;!stopPlaying&&!mediaExit;i=(i+1)%5){
  auto& h=hdr[i];while(h.dwFlags&WHDR_INQUEUE&&!stopPlaying)Sleep(4);
  if(h.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(wave,&h,sizeof h);
  h={};h.lpData=samples[i];h.dwBufferLength=(DWORD)p.read(samples[i],4800,false);
  if(!h.dwBufferLength||stopPlaying)break;
  if(headless){decodedAudio+=h.dwBufferLength;continue;}
  if(!wave&&waveOutOpen(&wave,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)return;
  if(waveOutPrepareHeader(wave,&h,sizeof h)||waveOutWrite(wave,&h,sizeof h))break;
 }
 if(wave){
  for(auto& h:hdr)while((h.dwFlags&WHDR_INQUEUE)&&!stopPlaying&&!mediaExit)Sleep(5);
  waveOutReset(wave);for(auto& h:hdr)if(h.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(wave,&h,sizeof h);waveOutClose(wave);
 }
}
static bool decode(const string& file,bool preview,int kind,Pixels& pix){
 auto path=wide(file);if(path.find(L'"')!=wstring::npos)return false;
 ifstream in(fs::path(path),ios::binary);unsigned char magic[2]{};in.read((char*)magic,2);in.close();
 if(magic[0]==31&&magic[1]==139)return tgs(path,preview,pix);
 Process proc;
 wstring options=L"-i \""+path+L"\" -an -vf \"";
 if(!preview)options+=L"fps=20,";
 if(kind==8){
  pix.resize(720*720);
  options+=L"scale=720:720:force_original_aspect_ratio=decrease:flags=bicubic,format=bgra,pad=720:720:(ow-iw)/2:(oh-ih)/2:color=black@0\" ";
 }else options+=L"scale=224:224:force_original_aspect_ratio=decrease:flags=bicubic,format=bgra,pad=224:224:(ow-iw)/2:(oh-ih)/2:color=black@0\" ";
 options+=preview?L"-frames:v 1 ":L"-t 65 ";
 if(!proc.run(options+L"-pix_fmt bgra -f rawvideo pipe:1"))return false;
 thread audio;
 int frames=0;ULONGLONG start=0;
 while(!mediaExit&&(preview||!cancelled())){
  if(proc.read(pix.data(),pix.size()*4,preview)!=pix.size()*4)break;
  if(preview)return true;
  if(!frames){start=GetTickCount64();if(kind==2||kind==6||kind==8)audio=thread(sound,path);}
  auto target=start+50ULL*frames++;
  while(!cancelled()&&GetTickCount64()<target)Sleep(2);
  publish(pix);repaintMedia();
 }
 if(audio.joinable())audio.join();
 return frames>0;
}
static LoopSlot* animate(const string& path){
 LoopSlot* freeSlot=nullptr;
 for(auto& slot:loops){
  if(slot.path==path){slot.visible=true;return &slot;}
  if(slot.path.empty())freeSlot=&slot;
 }
 if(!freeSlot)return nullptr;
 freeSlot->visible=true;freeSlot->path=path;freeSlot->cancel=false;
 freeSlot->worker=thread([freeSlot]{
  currentLoop=freeSlot;
  try{
   Pixels buffer(edge*edge);
   while(!mediaExit&&!cancelled()&&decode(freeSlot->path,false,0,buffer)){}
  }catch(...){}
 });
 return freeSlot;
}
static void previewLoop(){
 while(!mediaExit){
  unique_lock<mutex> l(mediaGuard);mediaCV.wait(l,[]{return mediaExit||!toLoad.empty();});
  if(mediaExit)break;
  auto path=toLoad.front();toLoad.pop_front();l.unlock();
  Pixels pix(edge*edge);bool ok=false;
  try{ok=decode(path,true,0,pix);}catch(...){}
  l.lock();
  if(!posters.count(path))continue;
  if(ok)posters[path]=move(pix);age.push_back(path);
  if(age.size()>64){posters.erase(age.front());age.pop_front();}
  l.unlock();repaintMedia();
 }
}
static int drawClip(int x,int y,int w,int h,int kind,int key,const string& path){
 bool timeline=kind>=10;
 if(timeline)kind-=10;
 if(y+h<=0||y>=H)return 0;
 RECT r{x,y,x+w,y+h};if(key)hits.push_back({r,key});
 if(path.empty())return 0;
 lock_guard<mutex> l(mediaGuard);
 if(!posters.count(path)&&toLoad.size()<24){
  if(!previews.joinable())previews=thread(previewLoop);
  posters[path]={};toLoad.push_back(path);mediaCV.notify_one();
 }
 if(!posters.count(path))return 0;
 bool on=playing==path;
 auto slot=timeline&&!on&&!IsIconic(win)&&(kind==1||kind==2||kind==3||kind==6)?animate(path):nullptr;
 auto& pix=on&&!frame.empty()?frame:slot&&!slot->pixels.empty()?slot->pixels:posters[path];if(pix.empty())return 0;
 Gdiplus::Graphics g(dc);Gdiplus::GraphicsPath mask;
 if(kind==2){mask.AddEllipse(x,y,w,h);g.SetClip(&mask);}
 int side=pix.size()==720*720?720:edge;
 Gdiplus::Bitmap bmp(side,side,side*4,PixelFormat32bppARGB,(BYTE*)pix.data());
 g.DrawImage(&bmp,x,y,w,h);return on?2:slot&&!slot->pixels.empty()?3:1;
}
static void haltClip(){
 stopPlaying=true;if(playback.joinable())playback.join();
 lock_guard<mutex> l(mediaGuard);playing.clear();frame.clear();
}
static void mediaClose(){
 mediaExit=true;for(auto& slot:loops)slot.visible=false;finishLoops();mediaCV.notify_all();haltClip();
 if(previews.joinable())previews.join();
 if(converter.joinable())converter.join();
 posters.clear();age.clear();toLoad.clear();mediaExit=false;converting=0;
}
static i64 mediaOp(int op,i64 arg,const string& s){
 switch(op){
 case 60:return headless?decodedAudio.load():0;
 case 59:{lock_guard<mutex> l(mediaGuard);return playing==s;}
 case 50:{
  bool same;{lock_guard<mutex> l(mediaGuard);same=playing==s;}
  haltClip();if(same||s.empty())return 1;
  stopPlaying=false;{lock_guard<mutex> l(mediaGuard);playing=s;}
  playback=thread([s,arg]{
   Pixels pix(edge*edge);try{if(arg==5)sound(wide(s));else decode(s,false,(int)arg,pix);}catch(...){}
   {lock_guard<mutex> l(mediaGuard);playing.clear();frame.clear();}repaintMedia();
  });return 1;
 }
 case 51:haltClip();return 1;
 case 56:
 case 52:{
  bool capture=op==56;
  if(converting==1||(!capture&&s.empty())||s.find('"')!=string::npos||home.empty())return 0;
  if(capture&&(headless||activeCall))return 0;
  auto source=capture?recordingInput():wide(s);
  if(source.empty())return 0;
  stopCapture=false;
  if(converter.joinable())converter.join();
  auto dir=home/L"outgoing";fs::create_directories(dir);
  converted=(dir/(to_wstring(GetTickCount64())+(arg==2?L"-round.mp4":L"-gif.mp4"))).wstring();
  converting=1;
  converter=thread([source,arg,capture]{
   try{
    Process p;wstring opts=L"-i \""+source+L"\" -map 0:v:0 ";
    opts+=arg==2?L"-map 0:a:0? -t 60 -vf \"crop=min(iw\\,ih):min(iw\\,ih),scale=384:384,fps=25\" -c:a aac -b:a 64k ":L"-an -t 30 -vf \"scale=480:-2,fps=20\" ";
    bool ok=p.run(opts+L"-pix_fmt yuv420p -c:v libx264 -preset veryfast -crf 24 -movflags +faststart -n \""+converted+L"\"",capture);
    DWORD exitCode=1;auto deadline=GetTickCount64()+120000;
    bool stopping=false;
    while(ok&&!mediaExit&&GetTickCount64()<deadline&&WaitForSingleObject(p.process,50)==WAIT_TIMEOUT){
     if(capture&&stopCapture&&!stopping){stopping=true;deadline=GetTickCount64()+4000;DWORD n;WriteFile(p.control,"q",1,&n,nullptr);}
    }
    if(ok)GetExitCodeProcess(p.process,&exitCode);
    converting=exitCode==0?2:-1;
   }catch(...){converting=-1;}
   repaintMedia();
  });return 1;
 }
 case 57:stopCapture=true;return 1;
 case 58:if(headless&&home.empty()){home=fs::absolute("../.tools");return 1;}return 0;
 case 53:{int status=converting;if(status==2)output=utf(converted);return status;}
 case 54:mediaClose();return 1;
 case 55:{Pixels px(edge*edge);return decode(s,true,0,px);}
 }
 return 0;
}




