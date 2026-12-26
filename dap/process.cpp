#include "dap/process.h"

#include <array>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>

#include <reproc++/reproc.hpp>

#include "dap/client.h"

#ifndef _WIN32
#include <pthread.h>
#include <signal.h>
#endif

namespace dap {

namespace {

using reproc::milliseconds;

const auto stopActions = reproc::stop_actions{
    {reproc::stop::wait, milliseconds(1000)},
    {reproc::stop::terminate, milliseconds(1000)},
    {reproc::stop::kill, milliseconds(2000)},
};

#ifdef _WIN32
struct BrokenPipeGuard {};
#else
// Writing to a process which exited sends SIGPIPE, which ends this program. This blocks the
// signal in this thread only, without changing how the rest of the program handles it.
class BrokenPipeGuard {
  public:
    BrokenPipeGuard() {
        sigemptyset(&brokenPipe);
        sigaddset(&brokenPipe, SIGPIPE);
        wasPending = isPending();
        pthread_sigmask(SIG_BLOCK, &brokenPipe, &previous);
    }

    ~BrokenPipeGuard() {
        if (!wasPending && isPending()) {
            auto received = 0;
            sigwait(&brokenPipe, &received);
        }
        pthread_sigmask(SIG_SETMASK, &previous, nullptr);
    }

    BrokenPipeGuard(const BrokenPipeGuard &) = delete;
    BrokenPipeGuard &operator=(const BrokenPipeGuard &) = delete;

  private:
    static bool isPending() {
        auto pending = sigset_t();
        sigpending(&pending);
        return sigismember(&pending, SIGPIPE) == 1;
    }

    sigset_t brokenPipe;
    sigset_t previous;
    bool wasPending = false;
};
#endif

} // namespace

struct Process::Implementation {
    reproc::process process;
    std::function<void(const std::string &)> errorOutputHandler;

    // Empty if the stream was closed
    std::optional<std::string> read(reproc::stream stream) {
        auto buffer = std::array<std::uint8_t, 16 * 1024>();
        auto [size, error] = process.read(stream, buffer.data(), buffer.size());
        if (error) {
            return {};
        }
        return std::string(reinterpret_cast<const char *>(buffer.data()), size);
    }
};

Process::Process() : implementation(std::make_unique<Implementation>()) {}

Process::~Process() = default;

std::error_code Process::start(const ProcessOptions &options) {
    if (options.command.empty()) {
        return std::make_error_code(std::errc::invalid_argument);
    }
    auto processOptions = reproc::options();
    processOptions.env.behavior = reproc::env::extend;
    processOptions.env.extra = options.environment;
    processOptions.redirect.err.type = reproc::redirect::pipe;
    processOptions.stop = stopActions;
    if (!options.directory.empty()) {
        processOptions.working_directory = options.directory.c_str();
    }
    return implementation->process.start(options.command, processOptions);
}

bool Process::write(std::string_view bytes) {
    [[maybe_unused]] auto guard = BrokenPipeGuard();
    while (!bytes.empty()) {
        auto data = reinterpret_cast<const std::uint8_t *>(bytes.data());
        auto [size, error] = implementation->process.write(data, bytes.size());
        if (error == std::errc::interrupted) {
            continue;
        }
        if (error) {
            return false;
        }
        bytes.remove_prefix(size);
    }
    return true;
}

bool Process::poll(Client &client, std::chrono::milliseconds timeout) {
    using namespace reproc;

    auto &process = implementation->process;
    auto wait = milliseconds(static_cast<int>(timeout.count()));
    auto [events, error] = process.poll(event::out | event::err | event::exit, wait);
    if (!error && (events & event::exit) && !(events & event::out)) {
        // Programs started by the adapter may keep its output open, so do not wait for it to be
        // closed. Only read what is left.
        std::tie(events, error) = process.poll(event::out | event::err, milliseconds(100));
        if (!error && events == 0) {
            client.close();
            return false;
        }
    }
    // On Unix, a signal which this program handles interrupts the wait
    if (error == std::errc::timed_out || error == std::errc::interrupted) {
        return true;
    }
    if (error) {
        client.close();
        return false;
    }

    if (events & event::err) {
        auto text = implementation->read(stream::err);
        if (text && implementation->errorOutputHandler) {
            implementation->errorOutputHandler(*text);
        }
    }
    if (events & event::out) {
        auto bytes = implementation->read(stream::out);
        if (!bytes) {
            client.close();
            return false;
        }
        client.receive(*bytes);
    }
    return true;
}

void Process::onErrorOutput(std::function<void(const std::string &)> handler) {
    implementation->errorOutputHandler = std::move(handler);
}

int Process::stop() { return implementation->process.stop(stopActions).first; }

} // namespace dap
