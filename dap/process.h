#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace dap {

class Client;

struct ProcessOptions {
    /// The program and its arguments. The program is searched in PATH.
    std::vector<std::string> command;
    /// If empty, this is the current directory.
    std::string directory = {};
    /// Added to the environment of this process.
    std::map<std::string, std::string> environment = {};
};

/**
 * Runs a debug adapter, for programs which have no other way to do this. All the strings are
 * UTF-8, also on Windows. There are no threads: call poll() in a loop.
 */
class Process {
  public:
    Process();
    /// Stops the adapter, if it is still running.
    ~Process();

    Process(const Process &) = delete;
    Process &operator=(const Process &) = delete;

    /// Call once.
    std::error_code start(const ProcessOptions &options);

    /// Returns false if the adapter does not read anymore.
    bool write(std::string_view bytes);

    /// Waits for output of the adapter, and gives it to the client. When the adapter ends, this
    /// closes the client, and returns false.
    bool poll(Client &client, std::chrono::milliseconds timeout);

    /// Called from poll() with what the adapter writes to its standard error.
    void onErrorOutput(std::function<void(const std::string &)> handler);

    /// Waits a moment for the adapter to exit, and kills it if it does not. Returns its exit code.
    int stop();

  private:
    struct Implementation;
    std::unique_ptr<Implementation> implementation;
};

} // namespace dap
