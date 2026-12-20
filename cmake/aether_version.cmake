# Pin for aether-objects (Obj/Domain) and related Aether libraries.
# Directory of this module (safe when AppTraverse is an add_subdirectory/Android
# parent project). Prefer this over CMAKE_SOURCE_DIR for owned patches.
get_filename_component(APPTRAVERSE_CMAKE_DIR "${CMAKE_CURRENT_LIST_DIR}" ABSOLUTE)
get_filename_component(APPTRAVERSE_REPO_ROOT "${APPTRAVERSE_CMAKE_DIR}/.." ABSOLUTE)

# The only aether-objects patch order. CMakeLists.txt passes this list to CPM
# PATCHES and cmake/scripts/verify-aether-patch-chain.sh reads it from here.
# CPM applies patches only when it populates a new source directory; the
# directory hash follows this list of file names, not their contents, so a
# changed patch needs a new file name.
set(APPTRAVERSE_AETHER_OBJECTS_PATCH_NAMES
  ptr-ref-tree-index-v1
  obj-id-thread-safe-v1
)
set(APPTRAVERSE_AETHER_OBJECTS_PATCHES)
foreach(patch_name IN LISTS APPTRAVERSE_AETHER_OBJECTS_PATCH_NAMES)
  list(APPEND APPTRAVERSE_AETHER_OBJECTS_PATCHES
    "${APPTRAVERSE_CMAKE_DIR}/patches/aether-objects-${patch_name}.patch")
endforeach()

# This published base already contains the native graph/version-index extension.
# Keep its historical patches on disk; only subsequent fixes belong in this list.
set(APPTRAVERSE_AETHER_OBJECTS_GIT_TAG
  "2e2ac62eca981a1be748318060598852c78fc0c2")
set(APPTRAVERSE_AETHER_MISCPP_GIT_TAG "6839624442621a5b060ae610e91f480278ebaf6e")
set(APPTRAVERSE_AETHER_NUMERIC_GIT_TAG "d5969e7a50f1fbbf0a195bb8b256ad0c9c15115c")
set(APPTRAVERSE_AETHER_TELE_GIT_TAG "d7b05610e03750e017b8d227d468dd4950449af1")

if(APPTRAVERSE_CHAT_IPV4_MINIMUM)
  set(APPTRAVERSE_AETHER_OBJECTS_GIT_TAG "e7b67182c1641770a5c5d2414b0c292225cc6d93")
  set(APPTRAVERSE_AETHER_NUMERIC_GIT_TAG "897de0e4dd2bf923756014a80759a4369d6e03f0")
  set(APPTRAVERSE_AETHER_TELE_GIT_TAG "c3b164154a03425f4691d1b9d24bce2ac896b2b8")
endif()

# Both CPM and FetchContent allow caller-owned source overrides. Resolve the
# actual selected directory before validating it; FetchContent overrides skip
# population (including PATCHES). Never patch a supplied working tree in place.
set(_objects_source "")
foreach(_objects_override IN ITEMS CPM_aether-objects_SOURCE FETCHCONTENT_SOURCE_DIR_AETHER-OBJECTS)
  if(NOT "${${_objects_override}}" STREQUAL "")
    # Match the two APIs' relative-path bases, then pass absolute paths onward.
    if(_objects_override STREQUAL "CPM_aether-objects_SOURCE")
      set(_objects_source_base "${CMAKE_CURRENT_BINARY_DIR}")
    else()
      set(_objects_source_base "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    get_filename_component(_objects_candidate "${${_objects_override}}" REALPATH
      BASE_DIR "${_objects_source_base}")
    set(_objects_candidate_key "${_objects_candidate}")
    if(WIN32)
      string(TOLOWER "${_objects_candidate_key}" _objects_candidate_key)
    endif()
    if(_objects_source AND NOT _objects_candidate_key STREQUAL _objects_source_key)
      message(FATAL_ERROR "CPM_aether-objects_SOURCE and FETCHCONTENT_SOURCE_DIR_AETHER-OBJECTS must select the same caller-owned directory")
    endif()
    set(_objects_source "${_objects_candidate}")
    set(_objects_source_key "${_objects_candidate_key}")
  endif()
endforeach()
if(_objects_source)
  if(NOT EXISTS "${_objects_source}/src/aether-objects/obj/domain_buffer.h")
    message(FATAL_ERROR "Local Objects source must include AppTraverse's native graph patch chain; prepare it once before configuration")
  endif()
  file(READ "${_objects_source}/src/aether-objects/obj/obj_id.cpp" _objects_id_source)
  if(NOT _objects_id_source MATCHES "std::lock_guard[^{;]*\\{rng_mutex\\}")
    message(FATAL_ERROR "Local Objects source must include obj-id-thread-safe-v1; prepare a separate caller-owned source, never patch an active/shared cache")
  endif()
  file(READ "${_objects_source}/src/aether-objects/ptr/ref_tree.cpp" _objects_ref_tree_source)
  if(NOT _objects_ref_tree_source MATCHES "node_indices_->find\\(pointer\\)")
    message(FATAL_ERROR "Local Objects source must include ptr-ref-tree-index-v1; prepare a separate caller-owned source, never patch an active/shared cache")
  endif()
  set(CPM_aether-objects_SOURCE "${_objects_source}")
  set(FETCHCONTENT_SOURCE_DIR_AETHER-OBJECTS "${_objects_source}")
  set(APPTRAVERSE_AETHER_OBJECTS_PATCHES "")
endif()
