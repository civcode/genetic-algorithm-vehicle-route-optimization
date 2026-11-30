# FetchContent dependency policy (concept §16.3): release archives pinned by URL + URL_HASH SHA256,
# never GIT_TAG. The same digests are recorded in docker/deps-manifest.json and checked by
# scripts/fetch-deps.sh.
#
# Offline / container builds pass the archive paths:
#   -DCATCH2_ARCHIVE=/work/docker/deps/catch2-3.16.1.tar.gz   (compose.yaml does this)
# FETCHCONTENT_FULLY_DISCONNECTED stays OFF for those builds so URL_HASH is still verified.

# Keep third-party sources/builds out of the project tree: /opt/vrp-deps is a named volume.
# Must be set before include(FetchContent), which otherwise fixes the default ${CMAKE_BINARY_DIR}/_deps.
if(DEFINED ENV{VRP_DEPS_DIR} AND NOT FETCHCONTENT_BASE_DIR)
  set(FETCHCONTENT_BASE_DIR "$ENV{VRP_DEPS_DIR}/fetch" CACHE PATH "FetchContent source and build cache")
endif()

include(FetchContent)

set(CATCH2_ARCHIVE  "" CACHE STRING "Local archive overriding the Catch2 upstream URL")
set(CXXOPTS_ARCHIVE "" CACHE STRING "Local archive overriding the cxxopts upstream URL")
set(TBB_ARCHIVE     "" CACHE STRING "Local archive overriding the oneTBB upstream URL")
option(VRP_ALLOW_NETWORK_FALLBACK "Download from upstream when no local archive was given" ON)

# compose.yaml exports the archive paths; CMake cache options do not read the environment, so
# bridge them here. Without this the build would silently fall back to network fetches.
foreach(dep CATCH2 CXXOPTS TBB)
  if(NOT ${dep}_ARCHIVE AND DEFINED ENV{${dep}_ARCHIVE})
    set(${dep}_ARCHIVE "$ENV{${dep}_ARCHIVE}" CACHE STRING "Local archive (from environment)" FORCE)
    message(STATUS "${dep}: using archive from environment: $ENV{${dep}_ARCHIVE}")
  endif()
endforeach()

function(vrp_resolve_archive_url out_var archive upstream name)
  if(archive)
    if(NOT EXISTS "${archive}")
      message(FATAL_ERROR "${name}: archive '${archive}' not found (run scripts/fetch-deps.sh)")
    endif()
    if(NOT archive MATCHES "^[A-Za-z][A-Za-z0-9+.-]*:")
      set(archive "file://${archive}")      # FetchContent requires a URL scheme
    endif()
    message(STATUS "FetchContent ${name}: local archive ${archive}")
    set(${out_var} "${archive}" PARENT_SCOPE)
  elseif(VRP_ALLOW_NETWORK_FALLBACK)
    message(STATUS "FetchContent ${name}: upstream archive (network)")
    set(${out_var} "${upstream}" PARENT_SCOPE)
  else()
    message(FATAL_ERROR "${name}: no local archive and VRP_ALLOW_NETWORK_FALLBACK=OFF")
  endif()
endfunction()

# A disconnected build must already have the populated sources, otherwise it would silently
# re-resolve or build against a stale tree.
if(FETCHCONTENT_FULLY_DISCONNECTED)
  foreach(dep catch2 cxxopts tbb)
    if(NOT EXISTS "${FETCHCONTENT_BASE_DIR}/${dep}-src")
      message(FATAL_ERROR
        "FETCHCONTENT_FULLY_DISCONNECTED=ON but ${FETCHCONTENT_BASE_DIR}/${dep}-src is missing")
    endif()
  endforeach()
endif()

# Catch2 v3.16.1 (BSL-1.0) -> Catch2::Catch2 / Catch2::Catch2WithMain
vrp_resolve_archive_url(VRP_CATCH2_URL "${CATCH2_ARCHIVE}"
  "https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.tar.gz" "Catch2")
FetchContent_Declare(Catch2
  URL "${VRP_CATCH2_URL}"
  URL_HASH SHA256=d16bd1b8b2364918bd472cb216394acb93bde6784890df0d91bccfb3f28d777d
  SYSTEM)
set(CATCH2_BUILD_TEST_TARGET OFF CACHE BOOL "" FORCE)

# cxxopts v3.3.1 (MIT, header-only INTERFACE) -> cxxopts::cxxopts, used by src/app only
vrp_resolve_archive_url(VRP_CXXOPTS_URL "${CXXOPTS_ARCHIVE}"
  "https://github.com/jarro2783/cxxopts/archive/refs/tags/v3.3.1.tar.gz" "cxxopts")
FetchContent_Declare(cxxopts
  URL "${VRP_CXXOPTS_URL}"
  URL_HASH SHA256=3bfc70542c521d4b55a46429d808178916a579b28d048bd8c727ee76c39e2072
  SYSTEM)

FetchContent_MakeAvailable(Catch2 cxxopts)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)

# oneTBB 2023.2.0 (Apache-2.0): >= 2022.3.0 is required for cgroup CPU-quota aware sizing.
# Linked only through vrp_parallel_tbb, behind VRP_ENABLE_TBB (concept §5.3, §16.2).
if(VRP_ENABLE_TBB)
  vrp_resolve_archive_url(VRP_TBB_URL "${TBB_ARCHIVE}"
    "https://github.com/oneapi-src/oneTBB/archive/refs/tags/v2023.2.0.tar.gz" "oneTBB")
  FetchContent_Declare(tbb
    URL "${VRP_TBB_URL}"
    URL_HASH SHA256=80cb62e62defeee67ea1885a6f72d97ac81404f8fde9cded62fb51524808a30c
    SYSTEM)
  set(TBB_TEST OFF CACHE BOOL "" FORCE)
  # oneTBB 2023.2 pulls in HWLOC for its thread-composability manager; the pinned container image does not
  # ship it and we do not need NUMA-aware thread placement, so the integration stays dependency-free.
  set(TBB_WITH_HWLOC OFF CACHE BOOL "" FORCE)
  # The knob oneTBB 2023.2 actually uses for the HWLOC-dependent Thread Composability Manager: without it
  # pinned off, a reconfigure turns the missing HWLOC into a hard find_package(REQUIRED) failure.
  set(TCM_BUILD OFF CACHE BOOL "" FORCE)
  set(TCM_TEST OFF CACHE BOOL "" FORCE)
  set(TBB_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(TBB_BENCH OFF CACHE BOOL "" FORCE)
  set(TBB_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(tbb)

  # Only this target may touch oneTBB: it compiles the backend implementation itself, links the pinned
  # library, and defines VRP_WITH_TBB so vrp_parallel can see the declarations it dispatches to. Every
  # algorithm domain stays backend-agnostic.
  add_library(vrp_parallel_tbb STATIC src/parallel/tbb/execution_tbb.cpp)
  target_include_directories(vrp_parallel_tbb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
  target_link_libraries(vrp_parallel_tbb PUBLIC TBB::tbb)
  target_compile_definitions(vrp_parallel_tbb PUBLIC VRP_WITH_TBB)
endif()
