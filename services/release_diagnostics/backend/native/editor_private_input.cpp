#include "editor_private_input.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <aclapi.h>
#else
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace apptraverse::example::shared_editor {
void WipePrivate(std::string& value){std::fill(value.begin(),value.end(),'\0');value.clear();}
namespace {
bool Private(std::filesystem::path const& path){
#ifdef _WIN32
  PSID owner=nullptr;PACL acl=nullptr;PSECURITY_DESCRIPTOR descriptor=nullptr;
  auto status=GetNamedSecurityInfoW(const_cast<wchar_t*>(path.c_str()),SE_FILE_OBJECT,
      OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,&owner,nullptr,&acl,nullptr,&descriptor);
  if(status!=ERROR_SUCCESS)return false;
  bool safe=owner&&acl;
  BYTE system_buffer[SECURITY_MAX_SID_SIZE],admin_buffer[SECURITY_MAX_SID_SIZE];
  DWORD system_size=sizeof system_buffer,admin_size=sizeof admin_buffer;
  safe=safe&&CreateWellKnownSid(WinLocalSystemSid,nullptr,system_buffer,&system_size)&&
      CreateWellKnownSid(WinBuiltinAdministratorsSid,nullptr,admin_buffer,&admin_size);
  for(DWORD i=0;safe&&i<acl->AceCount;++i){
    void* entry=nullptr;if(!GetAce(acl,i,&entry)){safe=false;break;}
    auto* header=static_cast<ACE_HEADER*>(entry);
    if(header->AceFlags&INHERIT_ONLY_ACE)continue;
    if(header->AceType==ACCESS_ALLOWED_ACE_TYPE){
      auto* ace=static_cast<ACCESS_ALLOWED_ACE*>(entry);auto sid=&ace->SidStart;
      if((ace->Mask&(FILE_READ_DATA|FILE_WRITE_DATA|GENERIC_READ|GENERIC_WRITE|GENERIC_ALL))&&
          !EqualSid(sid,owner)&&!EqualSid(sid,system_buffer)&&!EqualSid(sid,admin_buffer))safe=false;
    }else if(header->AceType!=ACCESS_DENIED_ACE_TYPE)safe=false;
  }
  LocalFree(descriptor);return safe;
#else
  struct stat info{};return lstat(path.c_str(),&info)==0&&S_ISREG(info.st_mode)&&
      info.st_uid==geteuid()&&(info.st_mode&0077)==0;
#endif
}
bool Read(std::istream& stream,std::size_t maximum,std::string& value,bool line){
  WipePrivate(value);char c;
  while(stream.get(c)){
    if(line&&(c=='\n'||c=='\r')){if(c=='\r'&&stream.peek()=='\n')stream.get(c);break;}
    if(value.size()==maximum){WipePrivate(value);return false;}value+=c;
  }
  if(stream.bad()||value.empty()){WipePrivate(value);return false;}return true;
}
}
bool ReadPrivateFile(std::filesystem::path const& path,std::size_t max,std::string& value){
  if(!Private(path))return false;
  std::ifstream stream{path,std::ios::binary};return stream&&Read(stream,max,value,false);
}
bool ReadPrivateStdin(std::size_t max,std::string& value,bool line){
#ifdef _WIN32
  auto input=GetStdHandle(STD_INPUT_HANDLE);DWORD mode=0;
  bool terminal=GetConsoleMode(input,&mode)!=0;
  if(terminal&&!SetConsoleMode(input,mode&~ENABLE_ECHO_INPUT))return false;
#else
  termios mode{};bool terminal=tcgetattr(STDIN_FILENO,&mode)==0;
  if(terminal){auto hidden=mode;hidden.c_lflag&=~ECHO;if(tcsetattr(STDIN_FILENO,TCSAFLUSH,&hidden)!=0)return false;}
#endif
  bool result=Read(std::cin,max,value,line);
#ifdef _WIN32
  if(terminal)SetConsoleMode(input,mode);
#else
  if(terminal)tcsetattr(STDIN_FILENO,TCSAFLUSH,&mode);
#endif
  return result;
}
}
