#include "editor_accounts.h"
#include "editor_private_input.h"
#include "editor_push.h"
#include "editor_endpoint.h"
#include "../update_lab/wire.h"
#include <chrono>
#include <charconv>
#include <filesystem>
#include <iostream>
#include <map>
#include <thread>
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/push_protocol.h"
#ifdef APPTRAVERSE_PUSH_NATIVE_NETWORK
#include "apptraverse/aether_connection.h"
#endif

namespace {
char const usage[]=
"Usage: shared_editor_push_cli --operation OP [options]\n"
"OP: configure, register, remove, notify, wake, status, authority-key, check-input, check-profile\n"
"  --profile PATH --accounts-service UID --push-service UID --app APP --email EMAIL\n"
"  --provider fcm|apns|web --target UID --registration-parent UID\n"
"  --document N (wake: exact shared document, caller and target must be members)\n"
"  --identity gui|headless|operator (admin default operator preserves CLI profiles)\n"
"Device register/remove/wake: select the actual GUI/headless identity explicitly.\n"
"--profile is the application profile root; SDK is PROFILE/sdk, not PROFILE/ui.\n"
"check-profile resolves public identity/path and checks the exclusive profile lock.\n"
"  --password-file PRIVATE_FILE | --password-stdin\n"
"  --input-file PRIVATE_FILE | --input-stdin\n"
"  --upload-id UUID (optional stable configure operation for interrupted retries)\n"
"Password is read privately from the terminal if neither password option is set.\n"
"Input is provider credentials for configure, device address for register.\n"
"When both use stdin: first line password, remaining bytes input.\n"
"check-input validates bounded private file/stdin input locally, without network.\n"
"authority-key outputs APP=public DER-SPKI base64url for trusted server setup.\n"
"No password, credential, grant or account token is accepted as an argument.\n"
"Exit: 0 success; 2 usage; 3 private input/profile; 4 transport; 5 authorization; 6 push.\n";
bool Allowed(std::string const& name){
  return name=="--operation"||name=="--profile"||name=="--accounts-service"||
    name=="--push-service"||name=="--app"||name=="--email"||name=="--provider"||
    name=="--target"||name=="--registration-parent"||name=="--password-file"||
    name=="--input-file"||name=="--upload-id"||name=="--document"||name=="--identity";
}
}
int main(int argc,char** argv){
  using namespace apptraverse;using namespace apptraverse::example::shared_editor;
  EnableNoninteractiveCrt();
  if(argc==2&&std::string{argv[1]}=="--help"){std::cout<<usage;return 0;}
  std::map<std::string,std::string> args;
  for(int i=1;i<argc;++i){std::string name=argv[i];
    if(args.contains(name)){std::cerr<<usage;return 2;}
    if(name=="--password-stdin"||name=="--input-stdin")args[name]="yes";
    else if(Allowed(name)&&i+1<argc)args[name]=argv[++i];else{std::cerr<<usage;return 2;}
  }
  auto const operation=args["--operation"];
  auto identity=ParseEditorEndpointIdentity(args.contains("--identity")?args["--identity"]:"operator");
  if(!identity){std::cerr<<usage;return 2;}
  if((operation=="register"||operation=="remove"||operation=="wake")&&!args.contains("--identity")){
    std::cerr<<"Device operations require --identity gui, headless or operator\n";return 2;
  }
  bool input=operation=="configure"||operation=="register"||operation=="check-input";
  if((args.contains("--input-file")&&args.contains("--input-stdin"))||
      (args.contains("--password-file")&&args.contains("--password-stdin"))||
      (input&&!args.contains("--input-file")&&!args.contains("--input-stdin"))||
      (operation!="configure"&&operation!="register"&&operation!="remove"&&
       operation!="notify"&&operation!="wake"&&operation!="status"&&operation!="authority-key"&&operation!="check-input"&&operation!="check-profile")){
    std::cerr<<usage;return 2;
  }
  std::uint32_t document=0;
  if(operation=="wake"){
    auto const& text=args["--document"];auto number=std::from_chars(text.data(),text.data()+text.size(),document);
    if(number.ec!=std::errc{}||number.ptr!=text.data()+text.size()||!document||args["--target"].empty()){std::cerr<<usage;return 2;}
  }
  if(operation!="check-input"&&operation!="check-profile"&&(args["--profile"].empty()||args["--accounts-service"].empty()||
      args["--app"].empty()||args["--email"].empty()||
      (operation!="authority-key"&&args["--push-service"].empty()))){std::cerr<<usage;return 2;}
  std::filesystem::path profile;
  std::unique_ptr<update_lab::FileLock> profile_lock;
  if(operation!="check-input"){
    if(args["--profile"].empty()){std::cerr<<usage;return 2;}
    std::error_code error;profile=std::filesystem::absolute(std::filesystem::u8path(args["--profile"]),error);
    if(!error)profile=std::filesystem::weakly_canonical(profile,error);
    if(error){std::cerr<<"Cannot resolve endpoint profile\n";return 3;}
    auto leaf=profile.filename().string();
    if((leaf=="sdk"||leaf=="ui")&&std::filesystem::is_directory(profile.parent_path()/"sdk",error)&&
        !(*identity==EditorEndpointIdentity::Operator&&std::filesystem::is_directory(EditorEndpointSdkPath(profile),error))){
      std::cerr<<"Use the application profile root, not its sdk/ui child\n";return 2;
    }
    auto const replica=profile/"replica";
    if(!args.contains("--identity")&&
        (std::filesystem::is_regular_file(EditorReplicaCheckpointDirectory(replica)/"user.bin",error)||
         std::filesystem::is_regular_file(replica/"user.bin",error))){
      std::cerr<<"Existing device profile requires explicit --identity gui, headless or operator\n";return 2;
    }
    profile_lock=std::make_unique<update_lab::FileLock>(EditorEndpointLockPath(profile));
    if(!profile_lock->acquired()){std::cerr<<"Endpoint profile is already open or unavailable\n";return 3;}
    if(operation=="check-profile"){
      std::cout<<"identity="<<(args.contains("--identity")?args["--identity"]:"operator")<<"\nclient="<<EditorEndpointClientName(*identity)
        <<"\nsdk="<<EditorEndpointSdkPath(profile).generic_string()<<"\nlock=editor-session.lock\n";return 0;
    }
  }
  std::string password,secret;
  auto fail_input=[&]{WipePrivate(password);WipePrivate(secret);std::cerr<<"Private input unavailable or invalid\n";return 3;};
  if(operation!="check-input"){
    bool read=args.contains("--password-file")?ReadPrivateFile(std::filesystem::u8path(args["--password-file"]),256,password):ReadPrivateStdin(256,password,true);
    if(!read)return fail_input();
    while(!password.empty()&&(password.back()=='\n'||password.back()=='\r'))password.pop_back();
    if(password.empty())return fail_input();
  }
  if(input){bool read=args.contains("--input-file")?ReadPrivateFile(std::filesystem::u8path(args["--input-file"]),65536,secret):ReadPrivateStdin(65536,secret);
    if(!read||!push::ValidUtf8(secret))return fail_input();
    if(operation=="register"){while(!secret.empty()&&(secret.back()=='\n'||secret.back()=='\r'))secret.pop_back();if(secret.empty()||secret.size()>push::kMaxValue)return fail_input();}
  }
  if(operation=="check-input"){WipePrivate(secret);std::cout<<"INPUT_READ_PASS\n";return 0;}
#ifndef APPTRAVERSE_PUSH_NATIVE_NETWORK
  WipePrivate(password);WipePrivate(secret);std::cerr<<"Native network adapter is not built\n";return 4;
#else
  auto adapters=MakeAetherConnectionAdapters(EditorEndpointSdkPath(profile),EditorEndpointClientName(*identity),{},true,true,{},args["--registration-parent"]);
  if(!adapters.transport||!adapters.presence){WipePrivate(password);WipePrivate(secret);std::cerr<<"Native connection unavailable\n";return 4;}
  ConnectionRuntime connection{std::move(adapters)};auto& transport=connection.Transport();
  std::unique_ptr<IEditorAccounts> accounts;std::unique_ptr<EditorPush> push;
  bool complete=false;int result=4;std::string account_token;
  auto finish=[&](PushResult value){complete=true;result=value.ok?0:6;if(value.ok)std::cout<<(value.public_value.empty()?"PUSH_ACCEPTED":value.public_value)<<'\n';};
  auto execute=[&]{
    if(operation=="configure")push->Configure(args["--provider"],std::move(secret),finish,args["--upload-id"]);
    else if(operation=="register")push->Register(args["--provider"],std::move(secret),finish);
    else if(operation=="remove")push->Remove(args["--provider"],finish);
    else if(operation=="notify")push->Notify(args["--target"],finish);
    else if(operation=="wake")push->Wake(ae::ObjId{document},args["--target"],finish);
    else push->Status(args["--provider"],finish);
  };
  auto start=std::chrono::steady_clock::now();
  while(!complete&&std::chrono::steady_clock::now()-start<std::chrono::seconds(180)){
    auto now=ReadConnectionTime();connection.Service(now);
    if(transport.Phase()==TransportPhase::Failed)break;
    if(!accounts&&transport.Ready()){
      accounts=MakeScopedEditorAccounts(transport,args["--accounts-service"],args["--app"]);
      if(operation!="authority-key")push=std::make_unique<EditorPush>(transport,args["--push-service"],args["--app"]);
      accounts->Authenticate(false,args["--email"],std::move(password),[&](AccountResult login){
        if(!login.ok){complete=true;result=5;return;}account_token=std::move(login.value);
        if(operation=="authority-key")accounts->ProviderPublicKey(account_token,[&](AccountResult key){
          complete=true;result=key.ok?0:5;if(key.ok)std::cout<<args["--app"]<<'='<<key.value<<'\n';
        });
        else {
          auto authorized=[&](AccountResult grant){
          if(!grant.ok){complete=true;result=5;return;}
          push->Authorize(std::move(grant.value),[&](PushResult auth){if(!auth.ok){complete=true;result=5;return;}execute();});
          };
          if(operation=="wake")accounts->WakeGrant(account_token,ae::ObjId{document},args["--target"],args["--push-service"],authorized);
          else accounts->ProviderGrant(account_token,operation=="configure"||operation=="status"?"push-admin":operation=="notify"?"push-notify":"push-device",args["--push-service"],authorized);
        }
      });
    }
    if(accounts)accounts->Service(now.monotonic_us);if(push)push->Service(now.monotonic_us);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  WipePrivate(password);WipePrivate(secret);WipePrivate(account_token);
  if(result)std::cerr<<"Push operation failed (transport, authorization or provider)\n";return result;
#endif
}
