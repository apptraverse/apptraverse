#include "apptraverse/platform/web/web_ui_text_control_presenter.h"
#include <emscripten.h>
#include "apptraverse/platform/web/web_js_handle.h"
#include "apptraverse/platform/web/web_presentation_host.h"
#include "apptraverse/platform/web/web_ui_dom_em.h"
#include "apptraverse/platform/web/web_ui_window_presenter.h"
namespace apptraverse::ui::web {
extern "C" {
EMSCRIPTEN_KEEPALIVE void ApptraverseWebTextEdited(void* p, char const* text) {
  static_cast<WebTextControlPresenter*>(p)->QueueEditedFromUi(text);
}
EMSCRIPTEN_KEEPALIVE void ApptraverseWebTextAccepted(void* p) {
  static_cast<WebTextControlPresenter*>(p)->QueueAcceptFromUi();
}
}
// clang-format off
APPTRAVERSE_EM_JS_HANDLE(
    CreateText, (int kind, int id, void* self, int coalesce),
    (kind, id, self, coalesce), {
      var el = document.createElement(
          kind === 0 ? 'span' : kind === 1 ? 'input' : 'textarea');
      el.dataset.apptraverseControlId = String(id);
      el.style.boxSizing = 'border-box';
      const submit = () => {
        var p = stringToNewUTF8(el.value);
        Module._ApptraverseWebTextEdited(self, p);
        _free(p);
      };
      const edits = coalesce && kind !== 0
          ? {dirty: false, inFlight: false, composing: false} : null;
      if (edits) {
        edits.flush = force => {
          if (!edits.dirty || (!force && (edits.inFlight || edits.composing)) ||
              el.disabled || el.readOnly) return;
          edits.dirty = false;
          edits.inFlight = true;
          submit();
        };
        edits.startComposition = () => { edits.composing = true; };
        edits.endComposition = () => {
          edits.composing = false;
          edits.flush(false);
        };
        el.addEventListener('compositionstart', edits.startComposition);
        el.addEventListener('compositionend', edits.endComposition);
        el.__apptraverseTextEdits = edits;
      }
      el.__edit = () => {
        if (edits) {
          edits.dirty = true;
          edits.flush(false);
        } else {
          submit();
        }
      };
      el.__accept = e => {
        if (e.key === 'Enter' && kind === 1 && !e.isComposing && !e.repeat &&
            !(edits && edits.composing)) {
          e.preventDefault();
          if (edits) edits.flush(true);
          Module._ApptraverseWebTextAccepted(self);
        }
      };
      if (kind !== 0) {
        el.addEventListener('input', el.__edit);
        el.addEventListener('keydown', el.__accept);
      }
      return Emval.toHandle(el);
    });
EM_JS(void, SyncText,
      (emscripten::EM_VAL handle, char const* str, char const* accessible,
       int enabled, int visible, int readOnly, int apply),
      {
        var el = Emval.toValue(Number(handle)),
            text = UTF8ToString(Number(str)),
            name = UTF8ToString(Number(accessible)),
            edits = el.__apptraverseTextEdits;
        if (edits) {
          if (apply) edits.inFlight = false;
          if (readOnly) {
            edits.dirty = false;
            edits.inFlight = false;
            edits.composing = false;
          } else if (!enabled && edits.inFlight) {
            edits.dirty = true;
            edits.inFlight = false;
          }
        }
        if (name)
          el.setAttribute('aria-label', name);
        else
          el.removeAttribute('aria-label');
        if (el.tagName === 'SPAN')
          el.textContent = text;
        else if ((apply || (edits && readOnly)) &&
                 !(edits && (edits.dirty || edits.composing)) && el.value !== text) {
          var a = el.selectionStart, z = el.selectionEnd,
              d = el.selectionDirection;
          el.value = text;
          if (document.activeElement === el)
            el.setSelectionRange(Math.min(a, text.length),
                                 Math.min(z, text.length), d);
        }
        el.disabled = !enabled;
        el.hidden = !visible;
        el.readOnly = !!readOnly;
        if (edits) edits.flush(false);
      });
EM_JS(void, LayoutText, (emscripten::EM_VAL handle, int x, int y, int w, int h),
      {
        Object.assign(Emval.toValue(Number(handle)).style, {
          position : 'absolute',
          left : x + 'px',
          top : y + 'px',
          width : w + 'px',
          height : h + 'px'
        });
      });
APPTRAVERSE_EM_JS_HANDLE(CaptureTextEdit, (emscripten::EM_VAL handle), (handle), {
  const el = Emval.toValue(Number(handle));
  const edits = el.__apptraverseTextEdits;
  const focused = document.activeElement === el;
  if (!edits || el.readOnly || !(focused || edits.dirty || edits.inFlight))
    return Emval.toHandle(undefined);
  return Emval.toHandle({
    value: el.value, start: el.selectionStart, end: el.selectionEnd,
    direction: el.selectionDirection, focused,
    dirty: edits.dirty, inFlight: edits.inFlight
  });
});
EM_JS(void, RestoreTextEdit, (emscripten::EM_VAL handle, emscripten::EM_VAL edit), {
  const el = Emval.toValue(Number(handle));
  const snapshot = Emval.toValue(Number(edit));
  el.__apptraverseTextEdits.dirty = snapshot.dirty;
  el.__apptraverseTextEdits.inFlight = snapshot.inFlight;
  el.value = snapshot.value;
  if (snapshot.focused) el.focus({preventScroll: true});
  el.setSelectionRange(snapshot.start, snapshot.end, snapshot.direction);
});
EM_JS(void, UnbindText, (emscripten::EM_VAL handle), {
  var el = Emval.toValue(Number(handle));
  const edits = el.__apptraverseTextEdits;
  if (edits) {
    el.removeEventListener('compositionstart', edits.startComposition);
    el.removeEventListener('compositionend', edits.endComposition);
  }
  el.removeEventListener('input', el.__edit);
  el.removeEventListener('keydown', el.__accept);
  delete el.__edit;
  delete el.__accept;
  delete el.__apptraverseTextEdits;
});
// clang-format on
void WebTextControlPresenter::OnLoad() {
  auto* w =
      static_cast<WebDesktopWindowPresenter*>(window_presenter.operator->());
  auto const* host = static_cast<WebPresentationHost const*>(presentation_host);
  element_ = CreateText(static_cast<int>(control->kind), control_id, this,
                        host->coalesce_native_text_edits);
  AppendDomChild(w->ClientMountHandle(), element_);
  if (remount_edit_) {
    RestoreTextEdit(element_, remount_edit_->as_handle());
    remount_edit_.reset();
  }
  Sync();
  w->RegisterChildControl(element_, control_id);
}
void WebTextControlPresenter::Sync() {
  std::string text = control->text;
  for (auto const& row : control->rows) {
    if (!text.empty()) text += '\n';
    text += row;
  }
  SyncText(element_, text.c_str(), control->accessible_label.c_str(),
           control->enabled, control->visible, control->read_only,
           control->revision >= pending_edit);
  if (!control->visible) return;
  auto r = window_presenter->ResolveChildLayout({0, 0, 1, 1, control_id});
  LayoutText(element_, r.x, r.y, r.width, r.height);
}
void WebTextControlPresenter::OnModelChanged() {
  Sync();
  static_cast<WebDesktopWindowPresenter*>(window_presenter.operator->())
      ->RefreshLayout();
}
void WebTextControlPresenter::OnUnload() {
  auto edit = emscripten::val::take_ownership(CaptureTextEdit(element_));
  if (!edit.isUndefined()) remount_edit_.emplace(std::move(edit));
  static_cast<WebDesktopWindowPresenter*>(window_presenter.operator->())
      ->UnregisterChildControl(element_);
  UnbindText(element_);
  RemoveDomNode(element_);
  ReleaseOwnedEmvalHandle(element_);
  element_ = nullptr;
}
}  // namespace apptraverse::ui::web
