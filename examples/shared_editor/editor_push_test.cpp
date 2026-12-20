#include "editor_accounts.h"
#include "editor_push.h"
#include "editor_push_local.h"
#include "../update_lab/wire.h"
#include "apptraverse/raw_service_router.h"
#include "apptraverse/push_protocol.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/single_file_user_storage.h"
#include <cstdlib>
#include <iostream>
#include <map>
#include <filesystem>
using namespace apptraverse;
using namespace apptraverse::example::shared_editor;
namespace {
#define CHECK(c) do{if(!(c)){std::cerr<<"CHECK failed " #c " line "<<__LINE__<<'\n';std::exit(1);}}while(false)
struct Fields {
  push::Bytes bytes;std::size_t offset{};
  explicit Fields(std::string const& encoded){
    std::string alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";unsigned n=0,bits=0;
    for(char c:encoded){auto index=alphabet.find(c);CHECK(index!=std::string::npos);n=(n<<6)|unsigned(index);bits+=6;if(bits>=8){bits-=8;bytes.push_back(static_cast<std::uint8_t>(n>>bits));}}
  }
  explicit Fields(push::Bytes b):bytes(std::move(b)){}
  std::uint64_t Number(){CHECK(bytes.size()-offset>=8);std::uint64_t n=0;for(unsigned i=0;i<8;++i)n|=std::uint64_t{bytes[offset++]}<<(8*i);return n;}
  std::string Text(){auto n=Number();CHECK(n<=bytes.size()-offset);std::string s(bytes.begin()+offset,bytes.begin()+offset+n);offset+=n;return s;}
};
class Transport final:public IConnectionTransport {
 public:
  RawServiceRouter router;update_lab::FrameAssembler account;
  std::map<std::uint8_t,std::vector<std::uint64_t>> requests;
  std::string uid="sender",uploaded,operation;
  bool drop_authorize=true,reject_device=false;unsigned account_resets{},push_resets{};
  void SetReceiver(Receiver)override{}
  bool ConfigureRawService(std::string const& uid,Receiver r,std::function<void()> reset)override{
    return router.Configure(uid,std::move(r),std::move(reset));
  }
  bool Send(std::string const& destination,push::Bytes const& bytes)override{
    if(destination=="accounts"){
      update_lab::FramePiece piece;CHECK(update_lab::Decode(bytes,piece));auto frame=account.Receive(piece);if(!frame)return true;
      Fields fields{frame->payload};CHECK(fields.Text()=="independent-app");CHECK(fields.Text()=="private-token");
      std::string answer;
      if(frame->kind==87){CHECK(fields.Text()=="push-admin");CHECK(fields.Text()=="push");answer="private-signed-grant";}
      else if(frame->kind==86){CHECK(fields.Number()==77);CHECK(fields.Text()=="target-uid");CHECK(fields.Text()=="push");answer="private-signed-grant";}
      else{CHECK(frame->kind==88);answer="public-key";}
      CHECK(fields.offset==fields.bytes.size());push::Bytes payload;for(unsigned i=0;i<8;++i)payload.push_back(static_cast<std::uint8_t>(answer.size()>>(8*i)));payload.insert(payload.end(),answer.begin(),answer.end());
      auto encoded=update_lab::Encode(update_lab::Frame{0x534e0001,90,{},0,payload,frame->request});
      router.Receive("accounts",update_lab::Encode(update_lab::FramePiece{frame->request,static_cast<std::uint32_t>(encoded.size()),0,encoded}));return true;
    }
    CHECK(destination=="push");push::Packet packet;CHECK(push::Decode(bytes,packet));requests[packet.method].push_back(packet.request);
    if(packet.method==5){CHECK(packet.value=="private-signed-grant");if(drop_authorize){drop_authorize=false;return true;}}
    else if(packet.method==6){Fields f{packet.value};CHECK(f.Text()=="independent-app");operation=f.Text();CHECK(operation.size()==36);CHECK(f.Text()=="web");CHECK(f.Number()==2501);}
    else if(packet.method==7){Fields f{packet.value};CHECK(f.Text()=="independent-app");CHECK(f.Text()==operation);CHECK(f.Number()==uploaded.size());auto chunk=f.Text();CHECK(chunk.size()<=1024);uploaded+=chunk;}
    else if(packet.method==8){Fields f{packet.value};CHECK(f.Text()=="independent-app");CHECK(f.Text()==operation);CHECK(uploaded==std::string(2501,'x'));}
    else if(packet.method==1)CHECK(packet.value=="device-registration-token");
    else if(packet.method==2)CHECK(packet.value=="target-uid");
    else if(packet.method==12){Fields f{packet.value};CHECK(f.Text()=="independent-app");CHECK(f.Text()=="target-uid");CHECK(f.Number()==77);CHECK(f.offset==f.bytes.size());}
    else if(packet.method==9||packet.method==11){Fields f{packet.value};CHECK(f.Text()=="independent-app");CHECK(f.Text()=="web");}
    else CHECK(false);
    push::Packet response{static_cast<std::uint8_t>(packet.method|0x80),packet.request,packet.method==9?"{\"configured\":true}":"",static_cast<std::uint8_t>(reject_device&&packet.method==1?1:0)};
    auto reply=push::Encode(response);auto middle=reply.size()/2;
    // Reentrant and split callbacks exercise ownership while Send is active.
    router.Receive("push",{reply.begin(),reply.begin()+middle});router.Receive("push",{reply.begin()+middle,reply.end()});return true;
  }
  LinkAvailability Availability(std::string const&)const override{return LinkAvailability::Unknown;}
  void Service(ConnectionTime)override{}void NetworkChanged(NetworkObservation)override{}
  bool Ready()const override{return true;}TransportPhase Phase()const override{return TransportPhase::Connected;}
  std::string const& EndpointId()const override{return uid;}std::string Name()const override{return "isolated-push";}
  bool WatchPeer(std::string const&)override{return true;}
};
}
int main(){
  EnableNoninteractiveCrt();
  std::error_code error;auto temporary=std::filesystem::temp_directory_path(error).lexically_normal();CHECK(!error);
  auto directory=(temporary/("apptraverse-push-local-"+std::to_string(ae::ObjId::GenerateUnique().id()))).lexically_normal();
  {
    EditorPushLocal local{directory,[]{return true;}};CHECK(local.Open());
    CHECK(local.Set("push","fcm","private-device-token",false));CHECK(local.Pending());
  }
  {
    EditorPushLocal local{directory,[]{return true;}};CHECK(local.Open());
    CHECK(local.Pending()&&local.Address()=="private-device-token"&&local.Provider()=="fcm");
    CHECK(local.Service()=="push"&&!local.Removing());
    CHECK(local.Set("push","fcm","rotated-device-token",false));CHECK(local.Confirm());
  }
  {
    EditorPushLocal local{directory,[]{return true;}};CHECK(local.Open());
    CHECK(!local.Pending()&&local.Address()=="rotated-device-token");CHECK(local.Set("push","fcm",{},true));
  }
  {
    EditorPushLocal local{directory,[]{return true;}};CHECK(local.Open());CHECK(local.Pending()&&local.Removing());CHECK(local.Confirm());
  }
  {
    EditorPushLocal local{directory,[]{return true;}};CHECK(local.Open());CHECK(!local.Pending()&&local.Address().empty()&&local.Provider().empty());
  }
  ae::RamDomainStorage checkpoint;
  auto const local_root = ae::ObjId{0x7e000005};
  CHECK(LoadUserStorageFile(checkpoint, directory));
  CHECK(checkpoint.state.contains(local_root));
  auto const scope = checkpoint.ReadObjectScope(local_root);
  CHECK(scope && scope->root_id == local_root && !scope->is_constant);
  for (auto const& entry : checkpoint.state) {
    CHECK(!checkpoint.IsConstantObject(entry.first));
  }
  CHECK(directory.is_absolute()&&std::filesystem::equivalent(directory.parent_path(),temporary)&&directory.filename().string().starts_with("apptraverse-push-local-"));
  std::filesystem::remove_all(directory,error);CHECK(!error);
  Transport transport;auto accounts=MakeScopedEditorAccounts(transport,"accounts","independent-app");
  auto push=std::make_unique<EditorPush>(transport,"push","independent-app");
  auto now=ReadConnectionTime().monotonic_us;bool granted=false,authorized=false;
  accounts->ProviderGrant("private-token","push-admin","push",[&](AccountResult result){CHECK(result.ok);granted=true;push->Authorize(std::move(result.value),[&](PushResult result){CHECK(result.ok);authorized=true;});});
  auto pump=[&](bool& done){for(unsigned i=0;!done&&i<500;++i){now+=10000;accounts->Service(now);push->Service(now);}CHECK(done);};pump(authorized);CHECK(granted);
  CHECK(transport.requests[5].size()==2&&transport.requests[5][0]==transport.requests[5][1]);
  bool key=false;accounts->ProviderPublicKey("private-token",[&](AccountResult result){CHECK(result.ok&&result.value=="public-key");key=true;});pump(key);
  bool done=false;push->Configure("web",std::string(2501,'x'),[&](PushResult result){CHECK(result.ok);done=true;});pump(done);CHECK(transport.requests[7].size()==3);
  done=false;push->Register("fcm","device-registration-token",[&](PushResult result){CHECK(result.ok);done=true;});pump(done);
  transport.reject_device=true;done=false;push->Register("fcm","device-registration-token",[&](PushResult result){CHECK(!result.ok);done=true;});pump(done);
  done=false;push->Notify("target-uid",[&](PushResult result){CHECK(result.ok);done=true;});pump(done);
  done=false;accounts->WakeGrant("private-token",ae::ObjId{77},"target-uid","push",[&](AccountResult result){CHECK(result.ok);push->Authorize(std::move(result.value),[&](PushResult auth){CHECK(auth.ok);push->Wake(ae::ObjId{77},"target-uid",[&](PushResult result){CHECK(result.ok);done=true;});});});pump(done);
  done=false;push->Status("web",[&](PushResult result){CHECK(result.ok&&result.public_value=="{\"configured\":true}");done=true;});pump(done);
  done=false;push->Remove("web",[&](PushResult result){CHECK(result.ok);done=true;});pump(done);
  // Removing one receiver cannot erase the other service's decoder/capability.
  push.reset();key=false;accounts->ProviderPublicKey("private-token",[&](AccountResult r){CHECK(r.ok);key=true;});
  accounts->Service(now+10000);CHECK(key&&transport.router.Contains("push"));
  unsigned a=0,b=0;transport.router.Configure("a",{},[&]{++a;});transport.router.Configure("b",{},[&]{++b;});transport.router.Reset("a");CHECK(a==1&&b==0);
  std::cout<<"PASS scoped native push, auth/service multiplex, chunk upload, stable retry, rejected device, private public-status boundary\n";
}
