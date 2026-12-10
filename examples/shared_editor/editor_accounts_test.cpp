#include "editor_accounts.h"
#include "editor_google_login.h"
#include "../update_lab/wire.h"

#include <cstdlib>
#include <deque>
#include <iostream>

using namespace apptraverse;
using namespace apptraverse::example::shared_editor;
namespace {
#define CHECK(condition) do { if (!(condition)) { \
  std::cerr << "CHECK failed: " #condition << " line " << __LINE__ << '\n'; \
  std::exit(1); } } while (false)

struct Reader {
  std::vector<std::uint8_t> const& bytes;
  std::size_t offset{};
  std::uint64_t Number() {
    CHECK(bytes.size() - offset >= 8);
    std::uint64_t result = 0;
    for (unsigned i = 0; i < 8; ++i) result |= std::uint64_t{bytes[offset++]} << (8 * i);
    return result;
  }
  std::string Text() {
    auto const count = Number(); CHECK(count <= bytes.size() - offset);
    std::string result{bytes.begin() + offset, bytes.begin() + offset + count};
    offset += static_cast<std::size_t>(count); return result;
  }
};
class AccountTransport final : public IConnectionTransport {
 public:
  bool available{true}, drop_first{true};
  std::vector<std::uint64_t> login_requests;
  std::vector<unsigned> commands;
  std::string uid{"authenticated-editor-endpoint"};
  Receiver receiver;
  update_lab::FrameAssembler assembly;
  std::deque<std::vector<std::uint8_t>> replies;
  std::string diagnostic_id,diagnostic_bytes;
  bool drop_diagnostic_chunk{true};
  void SetReceiver(Receiver) override {}
  bool Send(std::string const& destination, std::vector<std::uint8_t> const& bytes) override {
    CHECK(destination == "account-authority");
    update_lab::FramePiece piece; CHECK(update_lab::Decode(bytes, piece));
    auto frame = assembly.Receive(piece);
    if (!frame) return true;
    CHECK(frame->protocol == 0x534e0001);
    Reader request{frame->payload}; CHECK(request.Text() == "shared-editor");
    commands.push_back(frame->kind);
    std::string value;
    if (frame->kind == 77) {
      auto type=request.Text();CHECK(type=="desktop"||type=="web"||type=="ios");
      value = "{\"schema\":1,\"configured\":true,\"type\":\""+type+"\",\"client_id\":\"native-client.apps.googleusercontent.com\",\"generation\":1}";
    } else if(frame->kind==75) {
      CHECK(request.Number()==0);auto type=request.Text();CHECK(type=="web"||type=="ios");value="isolated-"+type+"-nonce";
    } else if (frame->kind == 10 || frame->kind == 11) {
      CHECK(request.Text() == "account@example.test");
      CHECK(request.Text() == "runtime-only-password");
      login_requests.push_back(frame->request);
      if (drop_first) { drop_first = false; return true; }
      value = "endpoint-bound-scoped-token";
    } else {
      CHECK(request.Text() == "endpoint-bound-scoped-token");
      if (frame->kind == 74) value = "account@example.test";
      else if(frame->kind==14){
        CHECK(request.Text()=="windows");CHECK(request.Text()=="R2");CHECK(request.Text()=="shared-editor");CHECK(request.Text()==std::string(40,'a'));CHECK(request.Text()==std::string(64,'b'));
      }
      else if(frame->kind==86){
        CHECK(request.Number()==123);CHECK(request.Text()=="member-endpoint");CHECK(request.Text()=="push-service");value=std::string(1400,'g');
      }
      else if(frame->kind==30){
        diagnostic_id=request.Text();CHECK(request.Text()=="model-event");CHECK(request.Text()=="isolated-native-upload");
        CHECK(request.Number()==2);CHECK(request.Number()==1);CHECK(request.Text()=="en");CHECK(request.Number()==9);CHECK(request.Number()==123);CHECK(request.Number()>60000);
        value=std::to_string(diagnostic_bytes.size());
      }else if(frame->kind==31){
        CHECK(request.Text()==diagnostic_id);auto offset=request.Number();auto bytes=request.Text();
        CHECK(bytes.size()<=48*1024&&offset<=diagnostic_bytes.size());
        if(offset==diagnostic_bytes.size())diagnostic_bytes+=bytes;
        else CHECK(diagnostic_bytes.substr(offset,bytes.size())==bytes);
        if(drop_diagnostic_chunk){drop_diagnostic_chunk=false;return true;}
        value=std::to_string(offset+bytes.size());
      }else if(frame->kind==32){
        CHECK(request.Text()==diagnostic_id);EditorDebugRecord record;
        CHECK(DecodeEditorDebugRecord({diagnostic_bytes.begin(),diagnostic_bytes.end()},record));
        CHECK(record.id==diagnostic_id&&record.before.size()==60000&&record.target==ae::ObjId{123});value=diagnostic_id;
      }
      else {
        CHECK(request.Number() == 123);
        if (frame->kind == 71) {
          CHECK(request.Text() == "member@example.test"); value = "account-invitation";
        } else if (frame->kind == 72) {
          CHECK(request.Text() == "host-endpoint");
          CHECK(request.Text() == "account-invitation"); value = "endpoint-document-grant";
        } else if (frame->kind == 73) {
          CHECK(request.Text() == "member-endpoint");
          CHECK(request.Text() == "endpoint-document-grant"); value = "member@example.test";
        } else CHECK(frame->kind == 70);
      }
    }
    CHECK(request.offset == request.bytes.size());
    std::vector<std::uint8_t> payload;
    auto const size = static_cast<std::uint64_t>(value.size());
    if(frame->kind!=14){
      for (unsigned i = 0; i < 8; ++i) payload.push_back(static_cast<std::uint8_t>(size >> (8 * i)));
      payload.insert(payload.end(), value.begin(), value.end());
    }
    auto encoded = update_lab::Encode(update_lab::Frame{0x534e0001, 90, {}, 0, payload, frame->request});
    auto const middle = encoded.size() / 2;
    // The raw channel may deliver native frame pieces out of order.
    for (auto const range : {std::pair{middle, encoded.size()}, std::pair{std::size_t{}, middle}}) {
      replies.push_back(update_lab::Encode(update_lab::FramePiece{frame->request,
          static_cast<std::uint32_t>(encoded.size()), static_cast<std::uint32_t>(range.first),
          {encoded.begin() + range.first, encoded.begin() + range.second}}));
    }
    return true;
  }
  LinkAvailability Availability(std::string const&) const override { return LinkAvailability::Unknown; }
  void Service(ConnectionTime) override {
    auto pending = std::move(replies); replies.clear();
    for (auto const& bytes : pending) if (receiver) receiver("account-authority", bytes);
  }
  void NetworkChanged(NetworkObservation) override {}
  bool Ready() const override { return true; }
  TransportPhase Phase() const override { return TransportPhase::Connected; }
  std::string const& EndpointId() const override { return uid; }
  std::string Name() const override { return "isolated-account-wire"; }
  bool WatchPeer(std::string const&) override { return true; }
  bool ConfigureRawService(std::string const& service, Receiver read, std::function<void()>) override {
    CHECK(service == "account-authority"); receiver = std::move(read); return available;
  }
};

void TestNativeScopedAccountWire() {
  AccountTransport transport;
  auto accounts = MakeEditorAccounts(transport, "account-authority");
  auto now = ReadConnectionTime().monotonic_us;
  auto pump = [&](bool& done) {
    for (unsigned count = 0; !done && count < 500; ++count) {
      now += 10000; accounts->Service(now); transport.Service({now, 0});
    }
    CHECK(done);
  };
  bool done = false;
  accounts->Authenticate(false, "ACCOUNT@EXAMPLE.TEST", "runtime-only-password",
      [&](AccountResult result) {
        CHECK(result.ok && result.value == "endpoint-bound-scoped-token"); done = true;
      });
  pump(done);
  done = false;
  accounts->GooglePublicConfig([&](AccountResult result) {
    CHECK(result.ok && PublishedGoogleDesktopClient(result.value) == "native-client.apps.googleusercontent.com"); done = true;
  });
  pump(done);
  CHECK(transport.login_requests.size() == 2 &&
        transport.login_requests[0] == transport.login_requests[1]);
  std::string const token = "endpoint-bound-scoped-token";
  auto complete = [&](std::string expected) {
    return [&, expected = std::move(expected)](AccountResult result) {
      CHECK(result.ok && result.value == expected); done = true;
    };
  };
  done=false;accounts->GooglePublicConfigFor("web",[&](AccountResult result){CHECK(result.ok&&result.value.find("\"type\":\"web\"")!=std::string::npos);done=true;});pump(done);
  done=false;accounts->GoogleChallengeFor("web",false,{},complete("isolated-web-nonce"));pump(done);
  done=false;accounts->GooglePublicConfigFor("ios",[&](AccountResult result){CHECK(result.ok&&PublishedGoogleClient(result.value,"ios")=="native-client.apps.googleusercontent.com"&&PublishedGoogleClient(result.value,"web").empty());done=true;});pump(done);
  done=false;accounts->GoogleChallengeFor("ios",false,{},complete("isolated-ios-nonce"));pump(done);
  done=false;accounts->EnrollTelemetry(token,"windows","R2","shared-editor",std::string(40,'a'),std::string(64,'b'),complete(""));pump(done);
  done=false;accounts->WakeGrant(token,ae::ObjId{123},"member-endpoint","push-service",complete(std::string(1400,'g')));pump(done);
  done = false; accounts->Identity(token, complete("account@example.test")); pump(done);
  done = false; accounts->OwnDocument(token, ae::ObjId{123}, complete("")); pump(done);
  done = false; accounts->Invite(token, ae::ObjId{123}, "member@example.test", complete("account-invitation")); pump(done);
  done = false; accounts->Claim(token, ae::ObjId{123}, "host-endpoint", "account-invitation", complete("endpoint-document-grant")); pump(done);
  done = false; accounts->Admit(token, ae::ObjId{123}, "member-endpoint", "endpoint-document-grant", complete("member@example.test")); pump(done);
  EditorDebugRecord diagnostic;
  diagnostic.id=NewEditorDebugId();diagnostic.source="model-event";diagnostic.scenario="isolated-native-upload";
  diagnostic.release=2;diagnostic.executable=1;diagnostic.locale="en";diagnostic.sequence=9;diagnostic.target=ae::ObjId{123};
  diagnostic.before.assign(60000,17);diagnostic.event_or_publication={1,2,3};
  done=false;accounts->UploadDiagnostic(token,diagnostic,complete(diagnostic.id));
  for(unsigned count=0;!done&&count<3000;++count){now+=10000;accounts->Service(now);transport.Service({now,0});}
  CHECK(done&&!transport.drop_diagnostic_chunk);
  accounts.reset(); CHECK(!transport.receiver);
  transport.available = false;
  accounts = MakeEditorAccounts(transport, "account-authority");
  done = false;
  accounts->Authenticate(false, "account@example.test", "runtime-only-password",
      [&](AccountResult result) { CHECK(!result.ok); done = true; });
  pump(done);
  std::cout << "PASS native scoped account wire, raw fragmentation, stable retry and capability failure\n";
}
}  // namespace
int main() {
  CHECK(PublishedGoogleDesktopClient("{\"schema\":1,\"configured\":false,\"type\":\"desktop\",\"client_id\":\"native.apps.googleusercontent.com\"}").empty());
  CHECK(PublishedGoogleDesktopClient("{\"schema\":1,\"configured\":true,\"type\":\"web\",\"client_id\":\"native.apps.googleusercontent.com\"}").empty());
  CHECK(PublishedGoogleDesktopClient("{\"schema\":1,\"configured\":true,\"type\":\"desktop\",\"client_id\":\"bad issuer\"}").empty());
  CHECK(PublishedGoogleDesktopClient("junk{\"schema\":1,\"configured\":true,\"type\":\"desktop\",\"client_id\":\"native.apps.googleusercontent.com\"}").empty());
  CHECK(PublishedGoogleDesktopClient("{\"schema\":1,\"configured\":true,\"configured\":false,\"type\":\"desktop\",\"client_id\":\"native.apps.googleusercontent.com\"}").empty());
  CHECK(PublishedGoogleDesktopClient("not-json").empty());
  TestNativeScopedAccountWire();
}
