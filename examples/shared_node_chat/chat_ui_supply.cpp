#include "chat_ui_model.h"

#ifdef APPTRAVERSE_CHAT_UI_PRODUCER
#  include "apptraverse/distill.h"

namespace apptraverse::chat::gui {
void BuildUiBacking(ae::RamDomainStorage& backing) {
  ae::Domain producer{backing};
  // BuildUi has its own identity range. Allocate the historical bases in
  // a separate stable range when finalizing the same supply on another run.
  ae::Domain::ObjectIdSequence bases{producer, ae::ObjId{10000},
                                     ae::ObjId{0x7fffffff}};
  auto root = BuildUi(producer);
  FinalizeDistilledGraph(*root);
  StabilizeDistilledPersistentSnapshot(*root);
  SaveDistilledRoot(*root);
}
}  // namespace apptraverse::chat::gui
#endif
