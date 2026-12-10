#include "editor_push.h"
#include <algorithm>
#include <array>
#include <deque>
#include <utility>
#include "aether-objects/obj/obj_id.h"
#include "apptraverse/push_protocol.h"

namespace apptraverse::example::shared_editor {
namespace {
void Wipe(std::string& value) { std::fill(value.begin(),value.end(),'\0'); value.clear(); }
void Wipe(push::Bytes& value) { std::fill(value.begin(),value.end(),0); value.clear(); }
struct Fields {
  push::Bytes bytes;
  void Number(std::uint64_t n) { for(unsigned i=0;i<8;++i) bytes.push_back(static_cast<std::uint8_t>(n>>(8*i))); }
  void Text(std::string const& s) { Number(s.size()); bytes.insert(bytes.end(),s.begin(),s.end()); }
  void Blob(std::string const& s,std::size_t offset,std::size_t count) {
    Number(count); bytes.insert(bytes.end(),s.begin()+offset,s.begin()+offset+count);
  }
  std::string Value() {
    constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string result; unsigned bits=0,n=0;
    for(auto c:bytes){n=(n<<8)|c;bits+=8;while(bits>=6){bits-=6;result+=alphabet[(n>>bits)&63];}}
    if(bits)result+=alphabet[(n<<(6-bits))&63]; Wipe(bytes); return result;
  }
};
bool Provider(std::string const& p) { return p=="fcm"||p=="apns"||p=="web"; }
std::string OperationId() {
  // Native random object identities, formatted as an RFC4122 UUID operation ID.
  std::array<unsigned,4> ids;
  for(auto& id:ids)id=ae::ObjId::GenerateUnique().id();
  char const hex[]="0123456789abcdef"; std::string out;
  for(unsigned i=0;i<32;++i){
    if(i==8||i==12||i==16||i==20)out+='-';
    auto nibble=(ids[i/8]>>((7-i%8)*4))&15;
    if(i==12)nibble=4; if(i==16)nibble=(nibble&3)|8; out+=hex[nibble];
  }
  return out;
}
}
struct EditorPush::Impl {
  struct Pending { push::Packet packet; Completion done; std::uint64_t next{},deadline{}; };
  IConnectionTransport& transport;
  std::string service,application;
  push::Reader reader;
  std::deque<Pending> pending;
  std::uint64_t now{ReadConnectionTime().monotonic_us},sequence{};
  bool configured{};
  Impl(IConnectionTransport& t,std::string s,std::string a):transport(t),service(std::move(s)),application(std::move(a)) {
    configured=transport.ConfigureRawService(service,[this](auto const& source,auto const& bytes){
      if(source!=service)return;
      reader.Feed(bytes,[this](push::Packet const& reply){
        if(pending.empty()||reply.request!=pending.front().packet.request||
            reply.method!=(pending.front().packet.method|0x80))return;
        auto done=std::move(pending.front().done);Wipe(pending.front().packet.value);pending.pop_front();
        if(done)done({reply.status==0,reply.method==0x89?reply.value:std::string{}});
      });
    },[this]{reader.Reset();});
  }
  ~Impl(){(void)transport.ConfigureRawService(service,{},{});for(auto& p:pending)Wipe(p.packet.value);}
  void Queue(std::uint8_t method,std::string value,Completion done) {
    if(pending.size()>=96||value.size()>push::kMaxValue||!push::ValidUtf8(value)) {
      Wipe(value);if(done)done({});return;
    }
    auto id=(std::uint64_t{ae::ObjId::GenerateUnique().id()}<<32)|++sequence;
    pending.push_back({{method,id,std::move(value),0},std::move(done),0,now+120000000});
  }
  Fields Scoped(std::string const& provider) { Fields fields;fields.Text(application);fields.Text(provider);return fields; }
};
EditorPush::EditorPush(IConnectionTransport& t,std::string uid,std::string app)
  :impl_(std::make_unique<Impl>(t,std::move(uid),std::move(app))){}
EditorPush::~EditorPush()=default;
void EditorPush::Service(std::uint64_t now) {
  auto& p=*impl_;p.now=now;if(p.pending.empty())return;
  auto& first=p.pending.front();
  if(!p.configured||now>=first.deadline){auto done=std::move(first.done);Wipe(first.packet.value);p.pending.pop_front();if(done)done({});return;}
  if(now<first.next)return;
  first.next=now+1000000;auto bytes=push::Encode(first.packet);
  (void)p.transport.Send(p.service,bytes);Wipe(bytes);
}
void EditorPush::Authorize(std::string grant,Completion done){impl_->Queue(5,std::move(grant),std::move(done));}
void EditorPush::Register(std::string provider,std::string address,Completion done){
  if(!Provider(provider)){Wipe(address);done({});return;}
  impl_->Queue(provider=="fcm"?1:provider=="apns"?3:4,std::move(address),std::move(done));
}
void EditorPush::Remove(std::string provider,Completion done){
  if(!Provider(provider)){done({});return;}impl_->Queue(11,impl_->Scoped(provider).Value(),std::move(done));
}
void EditorPush::Notify(std::string target,Completion done){impl_->Queue(2,std::move(target),std::move(done));}
void EditorPush::Wake(ae::ObjId document,std::string target,Completion done){
  if(!document.is_valid()){done({});return;}
  Fields fields;fields.Text(impl_->application);fields.Text(target);fields.Number(document.id());
  impl_->Queue(12,fields.Value(),std::move(done));
}
void EditorPush::Status(std::string provider,Completion done){
  if(!Provider(provider)){done({});return;}impl_->Queue(9,impl_->Scoped(provider).Value(),std::move(done));
}
void EditorPush::Configure(std::string provider,std::string credentials,Completion done,std::string operation){
  auto& p=*impl_;
  if(!Provider(provider)||credentials.empty()||credentials.size()>65536||p.pending.size()>16){Wipe(credentials);done({});return;}
  if(operation.empty())operation=OperationId();
  auto const chunks=(credentials.size()+1023)/1024;
  auto remaining=std::make_shared<std::size_t>(chunks+2);
  auto success=std::make_shared<bool>(true);
  auto completed=std::make_shared<Completion>(std::move(done));
  auto part=[remaining,success,completed](PushResult result){
    *success=*success&&result.ok;
    if(--*remaining==0&&*completed){auto finish=std::move(*completed);finish({*success,{}});}
  };
  Fields begin;begin.Text(p.application);begin.Text(operation);begin.Text(provider);begin.Number(credentials.size());
  p.Queue(6,begin.Value(),part);
  for(std::size_t offset=0;offset<credentials.size();offset+=1024){Fields chunk;chunk.Text(p.application);chunk.Text(operation);chunk.Number(offset);chunk.Blob(credentials,offset,std::min<std::size_t>(1024,credentials.size()-offset));p.Queue(7,chunk.Value(),part);}
  Fields end;end.Text(p.application);end.Text(operation);p.Queue(8,end.Value(),part);Wipe(credentials);
}
}
