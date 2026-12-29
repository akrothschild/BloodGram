struct Hit {RECT r;int id;};
static vector<Hit> hits;
static deque<int> events;
static HDC dc;
static HBITMAP surface;
static HGDIOBJ original;
static int W,H,hover,enterId,dragRow;
static POINT dragOrigin;
static bool dragging;
static bool used[3],headless,setting,inTray,trayAdded;
static const UINT taskbarReady=RegisterWindowMessageW(L"TaskbarCreated");
static bool trayIcon(DWORD command){
 if(headless)return false;
 NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=win;data.uID=1;
 data.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;data.uCallbackMessage=WM_APP+3;
 data.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
 wcscpy_s(data.szTip,L"BloodGram");
 return Shell_NotifyIconW(command,&data)!=FALSE;
}
static void restoreMain(HWND h){
 inTray=false;ShowWindow(h,IsIconic(h)?SW_RESTORE:SW_SHOW);
 SetForegroundWindow(h);events.push_back(1);
}
static WNDPROC oldEdit;
static HBRUSH fieldBrush;
static map<int,HFONT> fonts;
static ULONG_PTR token;
static map<wstring,unique_ptr<Gdiplus::Bitmap>> images;
static BYTE qr[qrcodegen_BUFFER_LEN_MAX];
static int qrSize;
#include "calls.inc"
#include "media.inc"
static int popup(const string& s){
 auto menu=CreatePopupMenu();size_t at=0;int id=1;
 while(at<s.size()){
  auto end=s.find('\n',at);auto item=wide(s.substr(at,end-at));
  AppendMenuW(menu,MF_STRING,id++,item.c_str());
  if(end==string::npos)break;at=end+1;
 }
 POINT p;GetCursorPos(&p);auto result=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,nullptr);DestroyMenu(menu);return result;
}
static COLORREF rgb(int n){return RGB(n>>16,n>>8,n);}
static HFONT font(int size){
 auto&f=fonts[size];
 if(!f)f=CreateFontW(-abs(size),0,0,0,size<0?600:400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
 return f;
}
static void box(RECT r,int color,int radius){
 Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
 Gdiplus::SolidBrush b(Gdiplus::Color(255,color>>16,color>>8,color));
 if(radius<=0){g.FillRectangle(&b,r.left,r.top,r.right-r.left,r.bottom-r.top);return;}
 int d=min<int>(2*radius,min(r.right-r.left,r.bottom-r.top));
 Gdiplus::GraphicsPath p;
 p.AddArc(r.left,r.top,d,d,180,90);p.AddArc(r.right-d,r.top,d,d,270,90);
 p.AddArc(r.right-d,r.bottom-d,d,d,0,90);p.AddArc(r.left,r.bottom-d,d,d,90,90);p.CloseFigure();g.FillPath(&b,&p);
}
static int hit(POINT p){
 for(auto it=hits.rbegin();it!=hits.rend();++it)if(PtInRect(&it->r,p))return it->id;
 return 0;
}
static LRESULT CALLBACK editProc(HWND h,UINT m,WPARAM a,LPARAM b){
 if(m==WM_KEYDOWN&&a==VK_RETURN){if(b&(1LL<<30))return 0;if(h==inputs[2])events.push_back(31);else if(enterId&&!(h==inputs[0]&&enterId==37))events.push_back(h==inputs[0]&&enterId==27?29:enterId);return 0;}
 if(m==WM_CHAR&&(a==13||a==9||a==27))return 0;
 if(m==WM_KEYDOWN&&a=='A'&&(GetKeyState(VK_CONTROL)&0x8000)){SendMessageW(h,EM_SETSEL,0,-1);return 0;}
 if(m==WM_KEYDOWN&&a==VK_TAB){
  for(int i=1;i<=3;i++){int j=((h==inputs[0]?0:h==inputs[1]?1:2)+i)%3;if(used[j]){SetFocus(inputs[j]);break;}}return 0;
 }
 if(m==WM_KEYDOWN&&a==VK_ESCAPE){events.push_back(90);return 0;}
 if(m==WM_SETFOCUS||m==WM_KILLFOCUS)events.push_back(1);
 return CallWindowProcW(oldEdit,h,m,a,b);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM a,LPARAM b){
 POINT p={GET_X_LPARAM(b),GET_Y_LPARAM(b)};
 if(taskbarReady&&m==taskbarReady&&!headless){
  trayAdded=trayIcon(NIM_ADD);
  if(!trayAdded&&inTray)restoreMain(h);
  return 0;
 }
 switch(m){
 case WM_APP+4:restoreMain(h);return 0;
 case WM_APP+3:
  if(b==WM_LBUTTONUP)restoreMain(h);
  if(b==WM_RBUTTONUP){
   SetForegroundWindow(h);int choice=popup("Open BloodGram\nQuit BloodGram");
   if(choice==1)restoreMain(h);
   if(choice==2)events.push_front(-1);
   PostMessageW(h,WM_NULL,0,0);
  }
  return 0;
 case WM_APP+2:if(events.empty()||events.back()!=2)events.push_back(2);return 0;
 case WM_ACTIVATE:events.push_back(1);return 0;
 case WM_CLOSE:events.push_front(trayAdded?96:-1);return 0;
 case WM_ENDSESSION:if(a)events.push_front(-1);return 0;
 case WM_GETMINMAXINFO:((MINMAXINFO*)b)->ptMinTrackSize={840,680};return 0;
 case WM_SIZE:if(a!=SIZE_MINIMIZED)events.push_back(1);return 0;
 case WM_KEYDOWN:if(a==VK_ESCAPE)events.push_back(90);return 0;
 case WM_COMMAND:if(HIWORD(a)==EN_CHANGE&&!setting&&LOWORD(a)==102)events.push_back(91);return 0;
 case WM_CTLCOLOREDIT:SetTextColor((HDC)a,rgb(0xf6f5f8));SetBkColor((HDC)a,rgb(0x212129));return (LRESULT)fieldBrush;
 case WM_LBUTTONDOWN:{
  int id=hit(p);
  if(id>=1000&&id<1000000){dragRow=id;dragOrigin=p;dragging=false;SetCapture(h);}
  return 0;
 }
 case WM_CAPTURECHANGED:dragRow=0;dragging=false;return 0;
 case WM_MOUSEMOVE:{int id=hit(p);
  if(dragRow&&(abs(p.x-dragOrigin.x)>GetSystemMetrics(SM_CXDRAG)||abs(p.y-dragOrigin.y)>GetSystemMetrics(SM_CYDRAG)))dragging=true;
  if(dragging){if(id!=hover){hover=id;events.push_back(1);}SetCursor(LoadCursor(nullptr,id>=500&&id<532?IDC_HAND:IDC_NO));return 0;}
  if(id>=5000000&&id<10000000)id=0;if(id!=hover){hover=id;events.push_back(1);}SetCursor(LoadCursor(nullptr,id?IDC_HAND:IDC_ARROW));return 0;}
 case WM_RBUTTONUP:
  if(hit(p)>=500&&hit(p)<532){events.push_back(hit(p)+100);return 0;}
  if(hit(p)==29){events.push_back(42);return 0;}
  for(auto it=hits.rbegin();it!=hits.rend();++it){
   auto [rect,id]=*it;
   if(id>=5000000&&id<10000000&&PtInRect(&rect,p)){events.push_back(id);break;}
  }
  return 0;
 case WM_LBUTTONUP:{
  int id=hit(p);
  if(dragRow){
   if(dragging){
    if(id>=500&&id<532)events.push_back(50000000+(dragRow-1000)*32+id-500);
   }else if(id==dragRow)events.push_back(id);
   ReleaseCapture();return 0;
  }
  if(id&&(id<5000000||id>=10000000)&&(id<1000||id>=1000000))events.push_back(id);
  return 0;
 }
 case WM_MOUSEWHEEL:ScreenToClient(h,&p);events.push_back((p.x<308?92:94)+(GET_WHEEL_DELTA_WPARAM(a)<0));return 0;
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;auto dest=BeginPaint(h,&ps);if(dc)BitBlt(dest,0,0,W,H,dc,0,0,SRCCOPY);EndPaint(h,&ps);return 0;}
 }
 return DefWindowProcW(h,m,a,b);
}
static bool initWindow(bool hidden){
 headless=hidden;
 if(!hidden){
  if(auto existing=FindWindowW(L"BloodGram.Native.1",nullptr)){
   PostMessageW(existing,WM_APP+4,0,0);return false;
  }
 }
 Gdiplus::GdiplusStartupInput settings;Gdiplus::GdiplusStartup(&token,&settings,nullptr);
 auto mod=GetModuleHandleW(nullptr);WNDCLASSW c={};c.hInstance=mod;c.lpfnWndProc=proc;
 c.lpszClassName=L"BloodGram.Native.1";c.hCursor=LoadCursor(nullptr,IDC_ARROW);c.hIcon=LoadIconW(mod,MAKEINTRESOURCEW(1));RegisterClassW(&c);
 win=CreateWindowW(c.lpszClassName,L"BloodGram",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1140,780,nullptr,nullptr,mod,nullptr);
 if(!win)return false;
 trayAdded=trayIcon(NIM_ADD);
 BOOL dark=TRUE;DwmSetWindowAttribute(win,20,&dark,sizeof dark);
 fieldBrush=CreateSolidBrush(rgb(0x212129));
 for(int i=0;i<3;i++){
  auto h=inputs[i]=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL,0,0,10,10,win,(HMENU)(INT_PTR)(100+i),mod,nullptr);
  SendMessageW(h,WM_SETFONT,(WPARAM)font(16),0);SendMessageW(h,EM_SETLIMITTEXT,i==2?128:4096,0);
  oldEdit=(WNDPROC)SetWindowLongPtrW(h,GWLP_WNDPROC,(LONG_PTR)editProc);
 }
 return true;
}
static int beginFrame(){
 RECT r;GetClientRect(win,&r);hits.clear();fill_n(used,3,false);enterId=0;
 if(!dc||((W!=r.right||H!=r.bottom)&&r.right>0&&r.bottom>0)){
  auto h=GetDC(win);if(!dc)dc=CreateCompatibleDC(h);else{SelectObject(dc,original);DeleteObject(surface);}
  W=max(1L,r.right);H=max(1L,r.bottom);surface=CreateCompatibleBitmap(h,W,H);original=SelectObject(dc,surface);
  ReleaseDC(win,h);SetBkMode(dc,TRANSPARENT);
 }
 return W;
}
API int bg_draw(int kind,int x,int y,int w,int h,int color,int size,int key,const char*data,size_t n){
 RECT r={x,y,x+w,y+h};auto text=wide(string(n?data:"",n));
 if(kind==0||kind==3){
  if(key){RECT clip,visible;if(GetClipBox(dc,&clip)!=ERROR&&IntersectRect(&visible,&clip,&r))hits.push_back({visible,key});}
  box(r,key&&key<5000000&&hover==key?color+0x101010:color,kind==3?10:size);
  if(!kind)return 0;
  color=0xffffff;kind=2;
 }
 if(kind==4){
  int i=key;used[i]=true;auto e=inputs[i];
  box(r,GetFocus()==e?0xe44760:0x363640,10);InflateRect(&r,-1,-1);box(r,0x212129,9);
  if((bool)SendMessageW(e,EM_GETPASSWORDCHAR,0,0)!=(size!=0))SendMessageW(e,EM_SETPASSWORDCHAR,size?0x25cf:0,0);
  SetWindowPos(e,nullptr,x+13,y+(h-22)/2,w-26,22,SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
  return 0;
 }
 if(kind==13)return drawClip(x,y,w,h,size,key,string(n?data:"",n));
 if(kind==5){DrawIconEx(dc,x,y,(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),IMAGE_ICON,w,h,LR_SHARED),w,h,0,nullptr,DI_NORMAL);return 0;}
 if(kind==6&&qrSize){
  int d=w/(qrSize+8),o=(w-d*qrSize)/2;
  box(r,0xffffff,12);for(int j=0;j<qrSize;j++)for(int i=0;i<qrSize;i++)if(qrcodegen_getModule(qr,i,j)){
   RECT q{x+o+i*d,y+o+j*d,x+o+i*d+d,y+o+j*d+d};FillRect(dc,&q,(HBRUSH)GetStockObject(BLACK_BRUSH));
  }return 0;
 }
 if(kind==14){
  // Keep the full-size viewer separate from the thumbnail cache.
  static wstring lastPhoto;
  static unique_ptr<Gdiplus::Bitmap> photo;
  if(text!=lastPhoto){photo.reset();lastPhoto=text;if(!text.empty())photo.reset(Gdiplus::Bitmap::FromFile(text.c_str()));}
  if(!photo||photo->GetLastStatus()!=Gdiplus::Ok||!photo->GetWidth()||!photo->GetHeight())return 0;
  double ratio=min(double(w)/photo->GetWidth(),double(h)/photo->GetHeight());
  int dw=int(photo->GetWidth()*ratio),dh=int(photo->GetHeight()*ratio);
  Gdiplus::Graphics g(dc);
  return g.DrawImage(photo.get(),x+(w-dw)/2,y+(h-dh)/2,dw,dh)==Gdiplus::Ok;
 }
 if(kind==7){
  if(images.size()>128)images.clear();
  auto&image=images[text];if(!image)image.reset(Gdiplus::Bitmap::FromFile(text.c_str()));
  if(image->GetLastStatus()==Gdiplus::Ok){Gdiplus::Graphics g(dc);Gdiplus::GraphicsPath p;p.AddEllipse(x,y,w,h);g.SetClip(&p);g.DrawImage(image.get(),x,y,w,h);}return 0;
 }
 if(kind==8){IntersectClipRect(dc,x,y,x+w,y+h);return 0;}
 if(kind==9){SelectClipRgn(dc,nullptr);return 0;}
 SelectObject(dc,font(size));SetTextColor(dc,rgb(color));
 UINT flags=DT_NOPREFIX|DT_EDITCONTROL;
 if(kind==12){DrawTextW(dc,text.c_str(),(int)text.size(),&r,DT_NOPREFIX|DT_CALCRECT);return r.right-r.left;}
 if(kind==10||kind==11)flags|=DT_WORDBREAK|(kind==11?DT_CALCRECT:0);
 else flags|=DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|(kind==2?DT_CENTER:0);
 return DrawTextW(dc,text.c_str(),(int)text.size(),&r,flags);
}
static i64 windowOp(int op,i64 arg,const string&s){
 switch(op){
 case 10:return initWindow(arg!=0);
 case 11:{
  if(events.empty())MsgWaitForMultipleObjectsEx(1,&wake,(DWORD)arg,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
  MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  if(events.empty())return 0;
  int id=events.front();events.pop_front();return id;
 }
 case 12:return beginFrame();
 case 13:return H;
 case 14:
  finishLoops();
  enterId=(int)arg;
  for(int i=0;i<3;i++)if(!used[i])ShowWindow(inputs[i],SW_HIDE);
  if(!headless&&!inTray&&!IsWindowVisible(win))ShowWindow(win,SW_SHOWNOACTIVATE);
  InvalidateRect(win,nullptr,FALSE);UpdateWindow(win);return hits.size();
 case 15:{wchar_t buf[4100];GetWindowTextW(inputs[arg],buf,4100);output=utf(buf);SecureZeroMemory(buf,sizeof buf);return output.size();}
 case 16:setting=true;SetWindowTextW(inputs[arg],wide(s).c_str());setting=false;return 1;
 case 39:if(headless)return worker.joinable()?0:1;return popup(s);
 case 17:{wchar_t file[32768]={};OPENFILENAMEW f={sizeof f};f.hwndOwner=win;f.lpstrFile=file;f.nMaxFile=32768;
 f.Flags=OFN_NOCHANGEDIR|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;
 if(GetOpenFileNameW(&f)){output=utf(file);return 1;}return 0;}
 case 18:ShellExecuteW(win,L"open",L"https://my.telegram.org/apps",nullptr,nullptr,SW_SHOWNORMAL);return 1;
 case 19:{time_t t=arg;tm local{},now{};time_t current=time(nullptr);localtime_s(&now,&current);if(localtime_s(&local,&t))return 0;
 char b[40];strftime(b,40,local.tm_yday==now.tm_yday&&local.tm_year==now.tm_year?"%H:%M":"%d %b %Y  %H:%M",&local);output=b;return 1;}
 case 20:if(!headless&&GetForegroundWindow()==win)SetFocus(inputs[arg]);return 1;
 case 21:if(trayAdded)trayIcon(NIM_DELETE);trayAdded=false;inTray=false;endAudio();mediaClose();DestroyWindow(win);images.clear();if(dc){SelectObject(dc,original);DeleteObject(surface);DeleteDC(dc);}
 for(auto &f:fonts)DeleteObject(f.second);DeleteObject(fieldBrush);Gdiplus::GdiplusShutdown(token);return 1;
 case 22:{BYTE tmp[qrcodegen_BUFFER_LEN_MAX];SecureZeroMemory(qr,sizeof qr);qrSize=0;
 if(!s.empty()&&qrcodegen_encodeText(s.c_str(),tmp,qr,qrcodegen_Ecc_MEDIUM,1,16,qrcodegen_Mask_AUTO,true))qrSize=qrcodegen_getSize(qr);
 SecureZeroMemory(tmp,sizeof tmp);return qrSize;}
 case 23:return GetTickCount64();
 case 24:{wchar_t file[32768]={};OPENFILENAMEW f={sizeof f};f.hwndOwner=win;f.lpstrFile=file;f.nMaxFile=32768;
 f.Flags=OFN_NOCHANGEDIR|OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
 if(!GetSaveFileNameW(&f))return 0;return CopyFileW(wide(s).c_str(),file,FALSE)?1:-1;}
 case 25:return GetFocus()==inputs[2];
 case 38:{auto value=wide(s);if(value.empty())return 0;
 int n=LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,value.data(),(int)value.size(),nullptr,0,nullptr,nullptr,0);
 wstring b(n,0);if(n)LCMapStringEx(LOCALE_NAME_INVARIANT,LCMAP_LOWERCASE,value.data(),(int)value.size(),b.data(),n,nullptr,nullptr,0);
 output=utf(b);return 1;}
 case 26:return GetForegroundWindow()==win&&!IsIconic(win);
 case 27:return hit({(LONG)(arg/10000),(LONG)(arg%10000)});
 case 34:{
  HMENU menu=CreatePopupMenu();
  AppendMenuW(menu,MF_STRING,1,L"Reply");
  AppendMenuW(menu,MF_STRING,5,L"Forward…");
  if(arg&1)AppendMenuW(menu,MF_STRING,2,L"Copy text");
  if(arg&2)AppendMenuW(menu,MF_STRING,3,L"Edit message");
  if(arg&4)AppendMenuW(menu,MF_STRING,4,L"Delete for me…");
  POINT p;GetCursorPos(&p);int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,nullptr);DestroyMenu(menu);return cmd;
 }
 case 35:{
  auto value=wide(s);size_t bytes=(value.size()+1)*sizeof(wchar_t);
  auto block=GlobalAlloc(GMEM_MOVEABLE,bytes);if(!block)return 0;
  auto dst=GlobalLock(block);if(!dst){GlobalFree(block);return 0;}
  memcpy(dst,value.c_str(),bytes);GlobalUnlock(block);
  if(OpenClipboard(win)){EmptyClipboard();bool ok=SetClipboardData(CF_UNICODETEXT,block)!=nullptr;CloseClipboard();if(ok)return 1;}
  GlobalFree(block);return 0;
 }
 case 36:return MessageBoxW(win,L"Delete this message for yourself?",L"BloodGram",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;
 case 37:{
  HANDLE ready=CreateEventW(nullptr,TRUE,TRUE,(L"Local\\BloodGramBench"+to_wstring(GetCurrentProcessId())).c_str());
  auto start=GetTickCount64();
  while(GetTickCount64()-start<6000){
   MsgWaitForMultipleObjectsEx(0,nullptr,1000,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
   MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
  }
  CloseHandle(ready);return 1;
 }
 case 31:if(headless){Gdiplus::Bitmap bmp(surface,nullptr);CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};return bmp.Save(wide(s).c_str(),&png,nullptr)==Gdiplus::Ok;}return 0;
 case 32:return qrSize;
 case 33:if(headless)Sleep((DWORD)arg);return 1;
 case 28:images.clear();return 1;
 case 29:ShowWindow(win,SW_HIDE);return 1;
 }
 return 0;
}

static i64 actionOp(int op,i64 arg,const string& data){
 static WINDOWPLACEMENT saved={sizeof saved};
 static LONG_PTR style=0;
 switch(op){
 case 76:if(trayAdded){inTray=true;ShowWindow(win,SW_HIDE);finishLoops();}return inTray;
 case 77:return !inTray;
 case 78:return !headless&&MessageBoxW(win,(L"Delete this Telegram folder on all devices?\n\n"+wide(data)+L"\n\nAll chats and group memberships will be kept.").c_str(),L"Delete folder",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES;
 case 74:{
  // Interpret a wall clock time in the user's local zone. Reject normalized
  // dates (including times skipped during the spring daylight saving change).
  if(data.size()!=16||data[4]!='-'||data[7]!='-'||data[10]!=' '||data[13]!=':')return 0;
  for(size_t i=0;i<16;++i)if(i!=4&&i!=7&&i!=10&&i!=13&&(data[i]<'0'||data[i]>'9'))return 0;
  tm local={};local.tm_isdst=-1;
  local.tm_year=stoi(data.substr(0,4))-1900;local.tm_mon=stoi(data.substr(5,2))-1;
  local.tm_mday=stoi(data.substr(8,2));local.tm_hour=stoi(data.substr(11,2));local.tm_min=stoi(data.substr(14,2));
  if(local.tm_year<100||local.tm_year>138)return 0;
  auto when=mktime(&local);char check[24]={};
  if(when<=time(nullptr)+10||when>2147483647||!strftime(check,sizeof check,"%Y-%m-%d %H:%M",&local)||data!=check)return 0;
  return when;
 }
 case 75:{
  auto later=time(nullptr)+3600;tm local={};localtime_s(&local,&later);
  char value[24]={};strftime(value,sizeof value,"%Y-%m-%d %H:%M",&local);output=value;return 1;
 }
 case 70:{
  if(headless||data.empty()||data.size()>4096)return 0;
  auto url=wide(data);
  if(url.find_first_of(L" \t\r\n\\\"")!=wstring::npos||url.find(L'\0')!=wstring::npos)return 0;
  size_t start=url.rfind(L"https://",0)==0?8:url.rfind(L"http://",0)==0?7:0;
  if(!start)return 0;
  auto host=url.substr(start,url.find_first_of(L"/?#",start)-start);
  if(host.empty()||host.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-")!=wstring::npos)return 0;
  CharLowerBuffW(host.data(),(DWORD)host.size());
  bool trusted=false;
  for(wstring domain:{L"telegram.org",L"telegram.me",L"telegram.dog",L"t.me",L"telegra.ph",L"te.legra.ph",L"graph.org",L"fragment.com",L"telesco.pe"}){
   if(host==domain||(host.size()>domain.size()&&host.compare(host.size()-domain.size()-1,domain.size()+1,L"."+domain)==0))trusted=true;
  }
  if(!trusted&&MessageBoxW(win,(L"Open this website in your browser?\n\n"+url).c_str(),L"Sponsored link",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return 0;
  return (INT_PTR)ShellExecuteW(win,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32;
 }
 case 71:if(!headless)MessageBoxW(win,wide(data).c_str(),L"Sponsor info",MB_OK|MB_ICONINFORMATION);return 1;
 case 72:{
  if(headless)return 0;
  auto menu=CreatePopupMenu();auto items=Json::parse(data);
  auto title=wide(items.at("title").get<string>());
  AppendMenuW(menu,MF_DISABLED|MF_STRING,0,title.c_str());AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
  int i=1;for(auto& v:items.at("options"))AppendMenuW(menu,MF_STRING,i++,wide(v.get<string>()).c_str());
  POINT p;GetCursorPos(&p);int selected=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,nullptr);DestroyMenu(menu);return selected;
 }
 case 73:{
  if(headless)return 0;
  if(arg&&!style){
   GetWindowPlacement(win,&saved);style=GetWindowLongPtrW(win,GWL_STYLE);
   MONITORINFO mi={sizeof mi};GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
   auto r=mi.rcMonitor;SetWindowLongPtrW(win,GWL_STYLE,style&~WS_OVERLAPPEDWINDOW);
   SetWindowPos(win,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
   SetFocus(win);
  }else if(!arg&&style){
   SetWindowLongPtrW(win,GWL_STYLE,style);style=0;SetWindowPlacement(win,&saved);
   SetWindowPos(win,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER);
  }
  return 1;
 }
 }
 return 0;
}


