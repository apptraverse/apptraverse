#include "editor_accounts.h"

#include <algorithm>
#include <charconv>
#include <deque>
#include <optional>
#include <span>
#include <utility>

#include "../update_lab/wire.h"

namespace apptraverse::example::shared_editor {
namespace {
constexpr std::uint32_t kProtocol = 0x534e0001;
constexpr char kApplication[] = "shared-editor";
enum Command : unsigned {
  Register = 10, Login = 11,
  Document = 70, Invitation = 71, ClaimInvitation = 72,
  Admission = 73, Identify = 74, GoogleBegin = 75, GoogleEnd = 76, Reply = 90, Error = 91
};
using Bytes = std::vector<std::uint8_t>;
struct Fields {
  Bytes bytes;
  void Number(std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
  }
  void Text(std::string const& text) {
    Number(text.size()); bytes.insert(bytes.end(), text.begin(), text.end());
  }
  void Blob(std::span<std::uint8_t const> bytes_in) {
    Number(bytes_in.size());bytes.insert(bytes.end(),bytes_in.begin(),bytes_in.end());
  }
};
std::optional<std::string> ReadText(Bytes const& bytes, std::size_t maximum) {
  if (bytes.size() < 8) return {};
  std::uint64_t size = 0;
  for (unsigned i = 0; i < 8; ++i) size |= std::uint64_t{bytes[i]} << (i * 8);
  if (size > maximum || size != bytes.size() - 8) return {};
  return std::string{bytes.begin() + 8, bytes.end()};
}
void Wipe(Bytes& bytes) { std::fill(bytes.begin(), bytes.end(), 0); bytes.clear(); }

class Accounts final : public IEditorAccounts {
 public:
  Accounts(IConnectionTransport& transport, std::string service, std::string application = kApplication)
      : transport_{transport}, service_{std::move(service)}, application_{std::move(application)} {
    configured_ = transport_.ConfigureRawService(service_,
        [this](auto const& source, auto const& bytes) {
          if (source != service_ || pending_.empty()) return;
          update_lab::FramePiece piece;
          if (!update_lab::Decode(bytes, piece)) return;
          auto frame = incoming_.Receive(piece);
          if (!frame || frame->protocol != kProtocol ||
              frame->request != pending_.front().frame.request ||
              (frame->kind != Reply && frame->kind != Error)) return;
          auto value = ReadText(frame->payload, 4096);
          auto callback = std::move(pending_.front().completion);
          bool const installation = pending_.front().frame.kind==14;
          bool const ok = frame->kind == Reply &&
              (installation ? frame->payload.empty() : value.has_value());
          Wipe(pending_.front().frame.payload); Wipe(pending_.front().encoded);
          pending_.pop_front();
          Wipe(frame->payload);
          if (callback) callback({ok, ok ? value.value_or("") : std::string{},
              ok ? std::string{} : value.value_or("Invalid account service reply")});
        }, [this] { incoming_.Clear(); });
  }
  ~Accounts() override {
    // The SDK connection is still alive; cancel callbacks before this owner.
    (void)transport_.ConfigureRawService(service_, {}, {});
    for (auto& pending : pending_) { Wipe(pending.frame.payload); Wipe(pending.encoded); }
  }
  void Service(std::uint64_t now) override {
    now_ = now;
    if (pending_.empty()) return;
    auto& first = pending_.front();
    if (!configured_ || now >= first.deadline) {
      auto callback = std::move(first.completion);
      Wipe(first.frame.payload); Wipe(first.encoded); pending_.pop_front();
      if (callback) callback({false, {}, configured_ ? "Account service unavailable" : "Account transport unavailable", configured_});
      return;
    }
    if (now < first.next) return;
    if (first.encoded.empty()) first.encoded = update_lab::Encode(first.frame);
    auto const count = std::min<std::size_t>(256, first.encoded.size() - first.offset);
    update_lab::FramePiece piece{first.frame.request,
        static_cast<std::uint32_t>(first.encoded.size()),
        static_cast<std::uint32_t>(first.offset),
        Bytes{first.encoded.begin() + first.offset,
              first.encoded.begin() + first.offset + count}};
    auto bytes = update_lab::Encode(piece);
    auto const request = first.frame.request;
    if (transport_.Send(service_, bytes) && !pending_.empty() &&
        pending_.front().frame.request == request) {
      auto& current = pending_.front();
      current.offset += count;
      if (current.offset == current.encoded.size()) {
        current.offset = 0; current.next = now + 2000000;
      }
    }
    Wipe(bytes); Wipe(piece.bytes);
  }
  void Authenticate(bool create, std::string email, std::string password, Completion callback) override {
    if (email.empty() || email.size() > 254 || password.empty() || password.size() > 256) {
      callback({false, {}, "Invalid email or password"}); return;
    }
    std::transform(email.begin(), email.end(), email.begin(), [](unsigned char c) {
      return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : static_cast<char>(c);
    });
    Fields fields; fields.Text(application_); fields.Text(email); fields.Text(password);
    std::fill(password.begin(), password.end(), '\0');
    Queue(create ? Register : Login, std::move(fields), std::move(callback));
  }
  void Identity(std::string token, Completion callback) override {
    Fields fields; Prefix(fields, token); Queue(Identify, std::move(fields), std::move(callback));
  }
  void OwnDocument(std::string token, ae::ObjId document, Completion callback) override {
    Fields fields; Prefix(fields, token); fields.Number(document.id());
    Queue(Document, std::move(fields), std::move(callback));
  }
  void Invite(std::string token, ae::ObjId document, std::string email, Completion callback) override {
    Fields fields; Prefix(fields, token); fields.Number(document.id()); fields.Text(email);
    Queue(Invitation, std::move(fields), std::move(callback));
  }
  void Claim(std::string token, ae::ObjId document, std::string host,
             std::string invitation, Completion callback) override {
    Fields fields; Prefix(fields, token); fields.Number(document.id());
    fields.Text(host); fields.Text(invitation);
    Queue(ClaimInvitation, std::move(fields), std::move(callback));
  }
  void Admit(std::string token, ae::ObjId document, std::string peer,
             std::string grant, Completion callback) override {
    Fields fields; Prefix(fields, token); fields.Number(document.id());
    fields.Text(peer); fields.Text(grant);
    Queue(Admission, std::move(fields), std::move(callback));
  }
  void GooglePublicConfig(Completion done) override {
    GooglePublicConfigFor("desktop",std::move(done));
  }
  void GooglePublicConfigFor(std::string type, Completion done) override {
    if(type!="desktop"&&type!="web"&&type!="ios"){done({false,{},"Invalid Google client type"});return;}
    Fields fields; fields.Text(application_); fields.Text(type);
    Queue(77, std::move(fields), std::move(done));
  }
  void GoogleChallenge(bool link, std::string token, Completion done) override {
    GoogleChallengeFor("desktop",link,std::move(token),std::move(done));
  }
  void GoogleChallengeFor(std::string type,bool link,std::string token,Completion done) override {
    if(type!="desktop"&&type!="web"&&type!="ios"){done({false,{},"Invalid Google client type"});return;}
    Fields fields; fields.Text(application_); fields.Number(link ? 1 : 0);
    if (link) fields.Text(token);
    fields.Text(type);
    Queue(GoogleBegin, std::move(fields), std::move(done));
  }
  void GoogleFinish(bool link, std::string token, std::string nonce,
                     std::string proof, Completion done) override {
    Fields fields; fields.Text(application_); fields.Number(link ? 1 : 0);
    if (link) fields.Text(token);
    fields.Text(nonce); fields.Text(proof);
    std::fill(proof.begin(), proof.end(), '\0');
    Queue(GoogleEnd, std::move(fields), std::move(done));
  }
  void ProviderGrant(std::string token, std::string capability, std::string target, Completion done) override {
    Fields fields; Prefix(fields, token); fields.Text(capability); fields.Text(target);
    Queue(87, std::move(fields), std::move(done));
  }
  void ProviderPublicKey(std::string token, Completion done) override {
    Fields fields; Prefix(fields, token); Queue(88, std::move(fields), std::move(done));
  }
  void WakeGrant(std::string token, ae::ObjId document, std::string target, std::string service, Completion done) override {
    Fields fields; Prefix(fields,token);fields.Number(document.id());fields.Text(target);fields.Text(service);
    Queue(86,std::move(fields),std::move(done));
  }
  void EnrollTelemetry(std::string token,std::string platform,std::string release,std::string product,std::string commit,std::string build_id,Completion done) override {
    Fields fields;Prefix(fields,token);fields.Text(platform);fields.Text(release);fields.Text(product);fields.Text(commit);
    if(!build_id.empty())fields.Text(build_id);
    Queue(14,std::move(fields),std::move(done));
  }
  void UploadDiagnostic(std::string token, EditorDebugRecord record, Completion done) override {
    auto upload=std::make_shared<Upload>();upload->token=std::move(token);upload->id=record.id;upload->done=std::move(done);
    if(!EncodeEditorDebugRecord(record,upload->bytes)) {upload->done({false,{},"Invalid diagnostic recording"});return;}
    Fields fields;Prefix(fields,upload->token);fields.Text(record.id);fields.Text(record.source);fields.Text(record.scenario);
    fields.Number(record.release);fields.Number(record.executable);fields.Text(record.locale);fields.Number(record.sequence);fields.Number(record.target.id());fields.Number(upload->bytes.size());
    Queue(30,std::move(fields),[this,upload](AccountResult result){
      if(!AdvanceUpload(upload,result))return;UploadNext(upload);
    });
  }
 private:
  struct Upload {
    std::string token,id;Bytes bytes;std::size_t offset{};Completion done;
    ~Upload(){std::fill(token.begin(),token.end(),'\0');Wipe(bytes);}
  };
  bool AdvanceUpload(std::shared_ptr<Upload> const& upload,AccountResult const& result) {
    std::size_t next=0;auto parsed=std::from_chars(result.value.data(),result.value.data()+result.value.size(),next);
    if(!result.ok||result.value.empty()||parsed.ec!=std::errc{}||parsed.ptr!=result.value.data()+result.value.size()||next<upload->offset||next>upload->bytes.size()){
      auto done=std::move(upload->done);if(done)done({false,{},"Diagnostic upload failed"});return false;
    }
    upload->offset=next;return true;
  }
  void UploadNext(std::shared_ptr<Upload> const& upload) {
    Fields fields;Prefix(fields,upload->token);fields.Text(upload->id);
    if(upload->offset==upload->bytes.size()) {
      Queue(32,std::move(fields),[upload](AccountResult result){
        bool ok=result.ok&&result.value==upload->id;auto done=std::move(upload->done);
        if(done)done({ok,ok?result.value:std::string{},ok?std::string{}:"Diagnostic publication failed"});
      });return;
    }
    auto end=std::min(upload->offset+48*1024,upload->bytes.size());fields.Number(upload->offset);
    fields.Blob(std::span{upload->bytes}.subspan(upload->offset,end-upload->offset));
    Queue(31,std::move(fields),[this,upload,end](AccountResult result){
      if(!AdvanceUpload(upload,result))return;
      if(upload->offset!=end){auto done=std::move(upload->done);if(done)done({false,{},"Invalid diagnostic receipt"});return;}
      UploadNext(upload);
    });
  }
  struct Pending {
    update_lab::Frame frame;
    Completion completion;
    Bytes encoded;
    std::size_t offset{};
    std::uint64_t deadline{}, next{};
  };
  IConnectionTransport& transport_;
  std::string service_, application_;
  update_lab::FrameAssembler incoming_;
  std::deque<Pending> pending_;
  bool configured_{};
  std::uint64_t now_{ReadConnectionTime().monotonic_us}, sequence_{};
  void Prefix(Fields& fields, std::string const& token) {
    fields.Text(application_); fields.Text(token);
  }
  void Queue(unsigned command, Fields fields, Completion callback) {
    if (pending_.size() >= 32) {
      Wipe(fields.bytes); callback({false, {}, "Account request queue is full", true}); return;
    }
    // Native random identity avoids reusing service receipt IDs after restart.
    auto const unique = ae::ObjId::GenerateUnique().id();
    auto const request = (std::uint64_t{unique} << 32) | ++sequence_;
    pending_.push_back({{kProtocol, command, {}, 0, std::move(fields.bytes), request},
        std::move(callback), {}, 0, now_ + 120000000, 0});
  }
};
}  // namespace
std::unique_ptr<IEditorAccounts> MakeEditorAccounts(
    IConnectionTransport& transport, std::string service_uid) {
  return std::make_unique<Accounts>(transport, std::move(service_uid));
}
std::unique_ptr<IEditorAccounts> MakeScopedEditorAccounts(
    IConnectionTransport& transport, std::string service_uid, std::string application) {
  return std::make_unique<Accounts>(transport, std::move(service_uid), std::move(application));
}
}  // namespace apptraverse::example::shared_editor
