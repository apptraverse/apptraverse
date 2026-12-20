#include "apptraverse/platform/web/web_js_handle.h"
#include "apptraverse/platform/web/web_ui_list_presenter.h"

#include <string>
#include <vector>

#include <emscripten.h>
#include <emscripten/em_js.h>
#include <emscripten/threading.h>

#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/platform/web/web_ui_dom_em.h"
#include "apptraverse/platform/web/web_ui_window_presenter.h"
#include "apptraverse/ui/ui_list_container.h"
#include "apptraverse/ui/ui_localization_string.h"

namespace apptraverse::ui::web {
namespace {

APPTRAVERSE_EM_JS_HANDLE(ApptraverseCreateListElement,
                        (int control_id, unsigned presenter_id, int selectable),
                        (control_id, presenter_id, selectable), {
  var list = document.createElement('div');
  list.className = 'apptraverse-list';
  list.dataset.apptraverseControlId = String(control_id);
  list.setAttribute('role', 'listbox');
  list.id = 'at-list-' + (presenter_id >>> 0);
  if (selectable) list.tabIndex = 0;
  return Emval.toHandle(list);
});

EM_JS(void, ApptraverseSetListAccessibleName,
      (emscripten::EM_VAL list, const char* name), {
  Emval.toValue(Number(list)).setAttribute('aria-label', UTF8ToString(Number(name)));
});

EM_JS(void, ApptraverseSetListLayout, (emscripten::EM_VAL list, int x, int y,
                                       int w, int h), {
  var style = Emval.toValue(Number(list)).style;
  style.position = 'absolute';
  style.left = x + 'px';
  style.top = y + 'px';
  style.width = w + 'px';
  style.height = h + 'px';
  style.overflow = 'auto';
});

EM_JS(int, ApptraverseListRowCount, (emscripten::EM_VAL list), {
  return Emval.toValue(Number(list)).children.length;
});

EM_JS(void, ApptraverseListClearRows, (emscripten::EM_VAL list), {
  var el = Emval.toValue(Number(list));
  el.__apptraverseRowsChanged = true;
  while (el.firstChild) {
    el.removeChild(el.firstChild);
  }
});

EM_JS(void, ApptraverseListAppendRow, (emscripten::EM_VAL list, int row_index,
                                        unsigned row_id, const char* text_utf8), {
  var el = Emval.toValue(Number(list));
  var row = document.createElement('div');
  row.className = 'apptraverse-list-row';
  row.dataset.rowIndex = String(row_index);
  row.dataset.rowId = String(row_id >>> 0);
  row.id = el.id + '-option-' + row_index;
  row.setAttribute('role', 'option');
  row.textContent = UTF8ToString(Number(text_utf8));
  el.appendChild(row);
  el.__apptraverseRowsChanged = true;
});

EM_JS(void, ApptraverseListUpdateRowText, (emscripten::EM_VAL list, int row_index,
                                            unsigned row_id, const char* text_utf8), {
  var el = Emval.toValue(Number(list));
  var row = el.children[row_index];
  if (row) {
    var text = UTF8ToString(Number(text_utf8)), identity = String(row_id >>> 0);
    if (row.textContent !== text || row.dataset.rowId !== identity) {
      row.textContent = text;
      row.dataset.rowId = identity;
      el.__apptraverseRowsChanged = true;
    }
  }
});

EM_JS(void, ApptraverseListApplySelection, (emscripten::EM_VAL list,
                                              int selection_index), {
  var el = Emval.toValue(Number(list));
  for (var i = 0; i < el.children.length; ++i) {
    var row = el.children[i];
    if (selection_index >= 0 && i === selection_index) {
      row.classList.add('apptraverse-list-row-selected');
      row.setAttribute('aria-selected', 'true');
    } else {
      row.classList.remove('apptraverse-list-row-selected');
      row.setAttribute('aria-selected', 'false');
    }
  }
  var selected = el.children[selection_index];
  if (!selected) {
    el.removeAttribute('aria-activedescendant');
  } else if (el.getAttribute('aria-activedescendant') !== selected.id) {
    el.setAttribute('aria-activedescendant', selected.id);
    if (document.activeElement === el) {
      selected.scrollIntoView({block: 'nearest', inline: 'nearest'});
    }
  }
});

EM_JS(void, ApptraverseBindListInteraction, (emscripten::EM_VAL list,
                                              void* self, int selectable), {
  var el = Emval.toValue(Number(list));
  var state = {alive: true, enabled: false, desired: null, pending: false,
    restoring: false, syncing: false, raf: 0, settle: 0, observer: null,
    ignoredTop: null, lastSent: null};
  el.__apptraverseListScroll = state;
  var cancelFrames = function() {
    if (state.raf) cancelAnimationFrame(state.raf);
    if (state.settle) cancelAnimationFrame(state.settle);
    state.raf = state.settle = 0;
  };
  var visible = function() {
    return el.isConnected && el.getClientRects().length && el.clientHeight > 0;
  };
  state.schedule = function() {
    if (!state.alive || !state.enabled || !state.pending || state.raf) return;
    state.raf = requestAnimationFrame(function() {
      state.raf = 0;
      // Paged windows are display:none until selected. ResizeObserver retries
      // when native layout gives the list its real visible client rectangle.
      if (!state.alive || !state.pending || !visible()) return;
      state.restoring = true;
      state.pending = false;
      var desired = state.desired;
      var row = Array.from(el.children).find(function(item) {
        return item.dataset.rowId === String(desired.row);
      });
      var target = 0;
      if (row) {
        var box = el.getBoundingClientRect(), rect = row.getBoundingClientRect();
        var offset = Math.min(desired.offset, Math.max(0, Math.ceil(rect.height) - 1));
        target = el.scrollTop + rect.top - (box.top + el.clientTop) + offset;
      }
      // Missing imported identities temporarily display top; never submit that
      // fallback as a replacement for the device's retained LOCAL anchor.
      el.scrollTop = Math.max(0, target);
      state.ignoredTop = el.scrollTop;
      state.lastSent = null;
      if (state.settle) cancelAnimationFrame(state.settle);
      state.settle = requestAnimationFrame(function() {
        state.settle = requestAnimationFrame(function() {
          state.settle = 0;
          if (state.alive) state.restoring = false;
        });
      });
    });
  };
  state.cancel = function() {
    cancelFrames();
    state.pending = state.restoring = false;
  };
  var userInput = function() {
    if (!state.enabled) return;
    state.cancel();
    // Keep the last programmatic coordinate ignored until native scrolling
    // actually moves it, even if an input arrives before the queued echo.
  };
  var scrollFn = function() {
    if (!state.alive || !state.enabled || state.syncing || state.pending ||
        state.restoring || !visible() || el.scrollTop === state.ignoredTop) return;
    var top = el.getBoundingClientRect().top + el.clientTop;
    var row = Array.from(el.children).find(function(item) {
      return item.getBoundingClientRect().bottom > top;
    });
    if (!row) return;
    var rect = row.getBoundingClientRect();
    var offset = Math.min(Math.max(0, Math.round(top - rect.top)),
                          Math.max(0, Math.ceil(rect.height) - 1));
    var identity = Number(row.dataset.rowId) >>> 0;
    var key = identity + ':' + offset;
    if (key === state.lastSent) return;
    state.ignoredTop = null;
    state.lastSent = key;
    Module['_ApptraverseWebUiListScrolled'](self, identity, offset);
  };
  state.scroll = scrollFn;
  state.input = userInput;
  el.addEventListener('scroll', scrollFn, {passive: true});
  ['wheel', 'touchstart', 'pointerdown', 'keydown'].forEach(function(name) {
    el.addEventListener(name, userInput, {passive: true});
  });
  var clickFn = function(ev) {
    if (ev.detail > 1) {
      return;
    }
    var row = ev.target.closest('.apptraverse-list-row');
    if (!row || !el.contains(row)) {
      return;
    }
    var idx = Number(row.dataset.rowIndex);
    Module['_ApptraverseWebUiListSelectionChanged'](self, idx);
  };
  var dblFn = function(ev) {
    var row = ev.target.closest('.apptraverse-list-row');
    if (!row || !el.contains(row)) {
      return;
    }
    var idx = Number(row.dataset.rowIndex);
    Module['_ApptraverseWebUiListRowActivated'](self, idx);
  };
  el.__apptraverseListClick = clickFn;
  el.__apptraverseListDblClick = dblFn;
  el.addEventListener('click', clickFn);
  el.addEventListener('dblclick', dblFn);
  if (selectable) {
    var keyFn = function(ev) {
      if (ev.defaultPrevented || ev.isComposing || ev.altKey || ev.ctrlKey ||
          ev.metaKey || ev.shiftKey || !el.children.length) return;
      var current = el.querySelector('[aria-selected="true"]');
      var index = current ? Number(current.dataset.rowIndex) : -1;
      var last = el.children.length - 1;
      if (ev.key === 'Enter') {
        if (index >= 0) {
          ev.preventDefault();
          Module['_ApptraverseWebUiListRowActivated'](self, index);
        }
        return;
      }
      var next;
      switch (ev.key) {
        case 'Home': next = 0; break;
        case 'End': next = last; break;
        case 'ArrowDown': next = Math.min(last, index + 1); break;
        case 'ArrowUp': next = index < 0 ? last : Math.max(0, index - 1); break;
        default: return;
      }
      ev.preventDefault();
      if (next !== index) Module['_ApptraverseWebUiListSelectionChanged'](self, next);
    };
    el.addEventListener('keydown', keyFn);
    el.__apptraverseListKey = keyFn;
  }
});

EM_JS(void, ApptraverseBeginListSync, (emscripten::EM_VAL list), {
  var state = Emval.toValue(Number(list)).__apptraverseListScroll;
  state.syncing = true;
});

EM_JS(void, ApptraverseRestoreListScroll, (emscripten::EM_VAL list,
                                         int enabled, unsigned row_id, int offset), {
  var el = Emval.toValue(Number(list)), state = el.__apptraverseListScroll;
  state.syncing = false;
  var rowsChanged = !!el.__apptraverseRowsChanged;
  el.__apptraverseRowsChanged = false;
  state.enabled = !!enabled;
  if (!state.enabled) {
    state.cancel();
    if (state.observer) state.observer.disconnect();
    state.observer = null;
    state.desired = null;
    return;
  }
  if (!state.observer) {
    state.observer = new ResizeObserver(function() {
      if (!state.alive || !state.enabled || !state.desired) return;
      state.pending = true;
      state.schedule();
    });
    state.observer.observe(el);
  }
  var desired = {row: row_id >>> 0, offset: Math.max(0, offset)};
  var changed = !state.desired || state.desired.row !== desired.row ||
                state.desired.offset !== desired.offset;
  state.desired = desired;
  // The mirror's acknowledgement of the current native position is not a new
  // restoration request. Unrelated publications leave the live viewport alone.
  if (rowsChanged || (changed && state.lastSent !== desired.row + ':' + desired.offset)) {
    state.pending = true;
    state.schedule();
  }
});

EM_JS(void, ApptraverseUnbindListInteraction, (emscripten::EM_VAL list), {
  var el = Emval.toValue(Number(list));
  var state = el.__apptraverseListScroll;
  if (state) {
    state.alive = false;
    state.cancel();
    if (state.observer) state.observer.disconnect();
    el.removeEventListener('scroll', state.scroll);
    ['wheel', 'touchstart', 'pointerdown', 'keydown'].forEach(function(name) {
      el.removeEventListener(name, state.input);
    });
    delete el.__apptraverseListScroll;
  }
  var clickFn = el.__apptraverseListClick;
  if (clickFn) {
    el.removeEventListener('click', clickFn);
    delete el.__apptraverseListClick;
  }
  var dblFn = el.__apptraverseListDblClick;
  if (dblFn) {
    el.removeEventListener('dblclick', dblFn);
    delete el.__apptraverseListDblClick;
  }
  var keyFn = el.__apptraverseListKey;
  if (keyFn) {
    el.removeEventListener('keydown', keyFn);
    delete el.__apptraverseListKey;
  }
});

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE void ApptraverseWebUiListSelectionChanged(void* ctx,
                                                                int row_index) {
  static_cast<WebListContainerPresenter*>(ctx)->HandleDomSelection(row_index);
}

EMSCRIPTEN_KEEPALIVE void ApptraverseWebUiListRowActivated(void* ctx,
                                                            int row_index) {
  static_cast<WebListContainerPresenter*>(ctx)->HandleDomActivation(row_index);
}

EMSCRIPTEN_KEEPALIVE void ApptraverseWebUiListScrolled(void* ctx,
                                                     unsigned row_id, int offset) {
  static_cast<WebListContainerPresenter*>(ctx)->HandleDomScroll(row_id, offset);
}

}  // extern "C"

struct WebListContainerDomRefs {
  emscripten::EM_VAL list_element{nullptr};
};

void WebListContainerPresenter::HandleDomSelection(int row_index) {
  if (applying_mirror_sync_) {
    return;
  }
  SubmitListRowSelectionChangedFromUi(static_cast<std::size_t>(row_index));
}

void WebListContainerPresenter::HandleDomActivation(int row_index) {
  if (applying_mirror_sync_) {
    return;
  }
  SubmitListRowActivatedFromUi(static_cast<std::size_t>(row_index));
}

void WebListContainerPresenter::HandleDomScroll(unsigned row_id, int offset) {
  if (applying_mirror_sync_) return;
  // Resolve the stable identity against the displayed mirror. A queued native
  // report may outlive a removed row; it must not address its replacement.
  container.Load();
  for (auto const& row : container->rows) {
    if (row.id().id() == row_id) {
      SubmitListScrollFromUi({row.id(), offset});
      return;
    }
  }
}

void WebListContainerPresenter::OnLoad() {
  if (!emscripten_is_main_browser_thread()) {
    WriteFatalStderr(
        "fatal: WebListContainerPresenter::OnLoad off main thread\n");
    std::abort();
  }
  auto* desktop =
      static_cast<WebDesktopWindowPresenter*>(window_presenter.operator->());
  emscripten::EM_VAL const parent = desktop->ClientMountHandle();
  if (parent == nullptr) {
    WriteFatalStderr(
        "fatal: WebListContainerPresenter::OnLoad missing client mount\n");
    std::abort();
  }

  dom_refs_ = new WebListContainerDomRefs();
  int const selectable = notify_list_selection_change ? 1 : 0;
  dom_refs_->list_element = ApptraverseCreateListElement(
      static_cast<int>(control_id), obj_id.id(), selectable);
  ApptraverseBindListInteraction(dom_refs_->list_element, this, selectable);
  AppendDomChild(parent, dom_refs_->list_element);
  SyncFromMirror();
  desktop->RegisterChildControl(dom_refs_->list_element, control_id);
}

void WebListContainerPresenter::SyncFromMirror() {
  int const language_index = window_presenter->locale->language_index();
  auto const accessible_name =
      window_presenter->ResolvePresentedWindowTitle(language_index);
  ApptraverseSetListAccessibleName(dom_refs_->list_element,
                                   accessible_name.c_str());
  std::vector<std::string> const desired =
      ResolveListRowPrimaryTexts(language_index);

  applying_mirror_sync_ = true;
  ApptraverseBeginListSync(dom_refs_->list_element);
  int const dom_count = ApptraverseListRowCount(dom_refs_->list_element);
  if (dom_count != static_cast<int>(desired.size())) {
    ApptraverseListClearRows(dom_refs_->list_element);
    for (std::size_t i = 0; i < desired.size(); ++i) {
      ApptraverseListAppendRow(dom_refs_->list_element, static_cast<int>(i),
                               container->rows[i].id().id(), desired[i].c_str());
    }
  } else {
    for (std::size_t i = 0; i < desired.size(); ++i) {
      ApptraverseListUpdateRowText(dom_refs_->list_element, static_cast<int>(i),
                                   container->rows[i].id().id(), desired[i].c_str());
    }
  }
  if (notify_list_selection_change) {
    ApptraverseListApplySelection(dom_refs_->list_element,
                                  container->PresentationSelectionIndex());
  }
  applying_mirror_sync_ = false;

  ui::UiControlLayout const layout =
      window_presenter->ResolveChildLayout({layout_x, layout_y, layout_width,
                                            layout_height, control_id});
  ApptraverseSetListLayout(dom_refs_->list_element, layout.x, layout.y,
                           layout.width, layout.height);
  auto const anchor = PresentationScrollAnchor();
  ApptraverseRestoreListScroll(dom_refs_->list_element, anchor.has_value() ? 1 : 0,
      anchor ? anchor->row_id.id() : 0, anchor ? anchor->offset_dip : 0);
}

void WebListContainerPresenter::OnModelChanged() { SyncFromMirror(); static_cast<WebDesktopWindowPresenter*>(window_presenter.operator->())->RefreshLayout(); }

void WebListContainerPresenter::OnUnload() {
  if (dom_refs_ == nullptr) {
    return;
  }
  static_cast<WebDesktopWindowPresenter*>(window_presenter.operator->())->UnregisterChildControl(dom_refs_->list_element);

  if (dom_refs_->list_element != nullptr) {
    ApptraverseUnbindListInteraction(dom_refs_->list_element);
    RemoveDomNode(dom_refs_->list_element);
    ReleaseOwnedEmvalHandle(dom_refs_->list_element);
    dom_refs_->list_element = nullptr;
  }
  delete dom_refs_;
  dom_refs_ = nullptr;
}

}  // namespace apptraverse::ui::web
