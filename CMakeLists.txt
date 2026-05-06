cmake_minimum_required(VERSION 4.0)
project(server LANGUAGES CXX)

# Header-only library carrying the real port + stubs.
add_library(server_headers INTERFACE)
target_compile_features(server_headers INTERFACE cxx_std_20)
target_sources(server_headers
  INTERFACE
    FILE_SET HEADERS
    BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}
    FILES
      AsynchronousEvent.hpp
      AsynchronousEventServer.hpp
      AsynchronousServiceMessageHandlerRegistry.hpp
      AsynchronousStateEvent.hpp
      AsyncStateEventRegisterTaskMessage.hpp
      AsyncStateEventUnregisterMessage.hpp
      AsyncTaskBasicMessage.hpp
      BasicMessage.hpp
      CustomTaskCompletionSource.hpp
      DeferredWeakCallbackUtil.hpp
      FireAndForgetBasicMessage.hpp
      IBasicMessageSender.hpp
      InlineCommitVector.hpp
      IWeakCallbackCreator.hpp
      IWeakCallbackReceiver.hpp
      ServiceProviderId.hpp
      WeakEventCallbackHandle.hpp
)

# Driver that forces template instantiation so the headers actually compile.
add_executable(server main.cpp)
target_link_libraries(server PRIVATE server_headers)
target_compile_options(server PRIVATE
  $<$<CXX_COMPILER_ID:MSVC>:/W4;/permissive->
  $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall;-Wextra;-Wpedantic>
)
