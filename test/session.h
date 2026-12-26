#pragma once

#include <string>

#include "dap/client.h"
#include "test.h"

constexpr dap::Integer breakpointLine = 6;

/// A whole debugging session of debuggee.cpp: stop on a breakpoint, look around, step, and
/// continue until the end. It is used with real adapters, and with recordings of them.
class DebugSession {
  public:
    DebugSession(dap::Client &client, std::string program, std::string source)
        : client(client), program(std::move(program)), source(std::move(source)) {}

    bool isInitialized = false;
    bool isFinished = false;

    void start() {
        client.onProtocolError([](const std::string &error) { CHECK_EQUAL(error, ""); });
        client.on<dap::InitializedEvent>([this](const auto &) { setBreakpoints(); });
        client.on<dap::StoppedEvent>([this](const auto &event) { stopped(event); });
        client.on<dap::ExitedEvent>([this](const auto &event) { exitCode = event.exitCode; });
        client.on<dap::TerminatedEvent>([this](const auto &) {
            client.send(dap::DisconnectRequest{}, [this](const auto &) { isFinished = true; });
        });
        client.send(dap::InitializeRequest{.adapterID = "test"}, [this](const auto &result) {
            if (result) {
                isInitialized = true;
                client.send(dap::LaunchRequest{{{"program", program}}}, expectSuccess);
            }
        });
    }

    void check() {
        CHECK(isInitialized);
        CHECK(isFinished);
        CHECK_EQUAL(stops, 2);
        CHECK(functionName.find("add") != std::string::npos);
        CHECK(callerName.find("main") != std::string::npos);
        CHECK_EQUAL(firstLine, breakpointLine);
        CHECK_EQUAL(secondLine, breakpointLine + 1);
        CHECK_EQUAL(variables["a"], "1");
        CHECK_EQUAL(variables["b"], "2");
        CHECK_EQUAL(sum, "3");
        CHECK_EQUAL(exitCode, 3);
    }

  private:
    static void expectSuccess(const dap::Result<dap::EmptyResponse> &result) {
        CHECK_EQUAL(result ? "" : result.error().message, "");
    }

    void setBreakpoints() {
        client.send(dap::SetBreakpointsRequest{.source = {.path = source},
                                               .breakpoints = {{.line = breakpointLine}}},
                    [](const auto &result) { CHECK(result && result->breakpoints.size() == 1); });
        client.send(dap::ConfigurationDoneRequest{}, expectSuccess);
    }

    void stopped(const dap::StoppedEvent &event) {
        stops++;
        threadId = event.threadId.value_or(0);
        client.send(dap::StackTraceRequest{.threadId = threadId}, [this](const auto &result) {
            CHECK(result && result->stackFrames.size() >= 2);
            if (!result || result->stackFrames.size() < 2) {
                client.send(dap::ContinueRequest{.threadId = threadId});
            } else if (stops == 1) {
                functionName = result->stackFrames[0].name;
                callerName = result->stackFrames[1].name;
                firstLine = result->stackFrames[0].line;
                lookAround(result->stackFrames[0].id);
            } else {
                secondLine = result->stackFrames[0].line;
                client.send(dap::ContinueRequest{.threadId = threadId});
            }
        });
    }

    void lookAround(dap::Integer frameId) {
        client.send(dap::ScopesRequest{.frameId = frameId}, [this, frameId](const auto &result) {
            CHECK(result && !result->scopes.empty());
            // Adapters disagree if arguments are in the scope of the local variables
            for (const auto &scope : result ? result->scopes : std::vector<dap::Scope>()) {
                if (scope.name.find("Register") == std::string::npos) {
                    readVariables(scope.variablesReference);
                }
            }
            client.send(
                dap::EvaluateRequest{.expression = "a + b", .frameId = frameId, .context = "watch"},
                [this](const auto &result) {
                    sum = result ? result->result : result.error().message;
                    client.send(dap::NextRequest{.threadId = threadId}, expectSuccess);
                });
        });
    }

    void readVariables(dap::Integer reference) {
        client.send(dap::VariablesRequest{.variablesReference = reference},
                    [this](const auto &result) {
                        CHECK(result);
                        for (const auto &variable :
                             result ? result->variables : std::vector<dap::Variable>()) {
                            variables[variable.name] = variable.value;
                        }
                    });
    }

    dap::Client &client;
    std::string program;
    std::string source;

    int stops = 0;
    dap::Integer threadId = 0;
    std::string functionName;
    std::string callerName;
    dap::Integer firstLine = 0;
    dap::Integer secondLine = 0;
    std::map<std::string, std::string> variables;
    std::string sum;
    dap::Integer exitCode = -1;
};
