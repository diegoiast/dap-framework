#pragma once

// The messages of the Debug Adapter Protocol which a client needs. The names and the meaning of
// the fields are from https://microsoft.github.io/debug-adapter-protocol/specification
//
// - Optional fields are std::optional. `null` is the same as a missing field.
// - Unknown fields are ignored.
// - A few fields are mandatory in the specification, but a message is useful without them. These
//   have a default value, and it is not an error if an adapter does not send them.
// - Values like StoppedEvent::reason are strings, as adapters may use values of their own.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace dap {

using json = nlohmann::json;
using Integer = std::int64_t;

// Common types

struct Source {
    std::optional<std::string> name = {};
    std::optional<std::string> path = {};
    std::optional<Integer> sourceReference = {};
    std::optional<std::string> presentationHint = {};
    std::optional<std::string> origin = {};
    /// Belongs to the adapter. Send it back as it was received.
    std::optional<json> adapterData = {};
};

struct SourceBreakpoint {
    Integer line = 0;
    std::optional<Integer> column = {};
    std::optional<std::string> condition = {};
    std::optional<std::string> hitCondition = {};
    std::optional<std::string> logMessage = {};
};

struct Breakpoint {
    std::optional<Integer> id;
    bool verified = false;
    std::optional<std::string> message;
    std::optional<Source> source;
    std::optional<Integer> line;
    std::optional<Integer> column;
    std::optional<Integer> endLine;
    std::optional<Integer> endColumn;
    std::optional<std::string> reason;
};

struct Thread {
    Integer id = 0;
    /// Empty if the adapter has no name for it: gdb does not send the field then.
    std::string name;
};

struct StackFrame {
    Integer id = 0;
    std::string name;
    /// Missing in code without debug information, such as system libraries.
    std::optional<Source> source;
    Integer line = 0;
    Integer column = 0;
    std::optional<Integer> endLine;
    std::optional<Integer> endColumn;
    std::optional<std::string> instructionPointerReference;
    std::optional<std::string> presentationHint;
};

struct Scope {
    std::string name;
    std::optional<std::string> presentationHint;
    Integer variablesReference = 0;
    std::optional<Integer> namedVariables;
    std::optional<Integer> indexedVariables;
    bool expensive = false;
};

struct Variable {
    std::string name;
    std::string value;
    std::optional<std::string> type;
    std::optional<std::string> evaluateName;
    /// If not 0, the variable has children: ask for them using VariablesRequest.
    Integer variablesReference = 0;
    std::optional<Integer> namedVariables;
    std::optional<Integer> indexedVariables;
    std::optional<std::string> memoryReference;
};

struct ExceptionBreakpointsFilter {
    std::string filter;
    std::string label;
    std::optional<std::string> description;
    /// The field `default` of the protocol.
    bool enabledByDefault = false;
    bool supportsCondition = false;
    std::optional<std::string> conditionDescription;
};

/// What the adapter can do. A feature which it does not mention is not supported.
struct Capabilities {
    std::optional<bool> supportsConfigurationDoneRequest;
    std::optional<bool> supportsFunctionBreakpoints;
    std::optional<bool> supportsConditionalBreakpoints;
    std::optional<bool> supportsHitConditionalBreakpoints;
    std::optional<bool> supportsLogPoints;
    std::optional<bool> supportsDataBreakpoints;
    std::optional<bool> supportsInstructionBreakpoints;
    std::optional<bool> supportsBreakpointLocationsRequest;
    std::optional<std::vector<ExceptionBreakpointsFilter>> exceptionBreakpointFilters;
    std::optional<bool> supportsExceptionInfoRequest;
    std::optional<bool> supportsEvaluateForHovers;
    std::optional<bool> supportsSetVariable;
    std::optional<bool> supportsSetExpression;
    std::optional<bool> supportsCompletionsRequest;
    std::optional<bool> supportsStepBack;
    std::optional<bool> supportsSteppingGranularity;
    std::optional<bool> supportsRestartRequest;
    std::optional<bool> supportsTerminateRequest;
    std::optional<bool> supportTerminateDebuggee;
    std::optional<bool> supportsDelayedStackTraceLoading;
    std::optional<bool> supportsModulesRequest;
    std::optional<bool> supportsLoadedSourcesRequest;
    std::optional<bool> supportsReadMemoryRequest;
    std::optional<bool> supportsWriteMemoryRequest;
    std::optional<bool> supportsDisassembleRequest;
    std::optional<bool> supportsCancelRequest;
    std::optional<bool> supportsANSIStyling;
};

// Responses

/// For requests which have nothing to return.
struct EmptyResponse {};

struct SetBreakpointsResponse {
    /// In the same order as in the request.
    std::vector<Breakpoint> breakpoints;
};

struct SetExceptionBreakpointsResponse {
    std::optional<std::vector<Breakpoint>> breakpoints;
};

struct ContinueResponse {
    /// If missing, all the threads continued.
    std::optional<bool> allThreadsContinued;
};

struct ThreadsResponse {
    std::vector<Thread> threads;
};

struct StackTraceResponse {
    std::vector<StackFrame> stackFrames;
    std::optional<Integer> totalFrames;
};

struct ScopesResponse {
    std::vector<Scope> scopes;
};

struct VariablesResponse {
    std::vector<Variable> variables;
};

struct EvaluateResponse {
    std::string result;
    std::optional<std::string> type;
    Integer variablesReference = 0;
    std::optional<Integer> namedVariables;
    std::optional<Integer> indexedVariables;
    std::optional<std::string> memoryReference;
};

// Requests

struct InitializeRequest {
    static constexpr std::string_view command = "initialize";
    using Response = Capabilities;

    std::optional<std::string> clientID = {};
    std::optional<std::string> clientName = {};
    std::string adapterID = {};
    std::optional<std::string> locale = {};
    bool linesStartAt1 = true;
    bool columnsStartAt1 = true;
    std::string pathFormat = "path";
    std::optional<bool> supportsVariableType = {};
    std::optional<bool> supportsVariablePaging = {};
    std::optional<bool> supportsRunInTerminalRequest = {};
    std::optional<bool> supportsANSIStyling = {};
};

/// Some adapters reply to this only after ConfigurationDoneRequest, so do not wait for the
/// response before setting breakpoints. Wait for InitializedEvent.
struct LaunchRequest {
    static constexpr std::string_view command = "launch";
    using Response = EmptyResponse;

    /// Each adapter has its own arguments, so this is sent as is.
    json arguments = json::object();
};

struct ConfigurationDoneRequest {
    static constexpr std::string_view command = "configurationDone";
    using Response = EmptyResponse;
};

struct DisconnectRequest {
    static constexpr std::string_view command = "disconnect";
    using Response = EmptyResponse;

    std::optional<bool> restart = {};
    std::optional<bool> terminateDebuggee = {};
};

struct TerminateRequest {
    static constexpr std::string_view command = "terminate";
    using Response = EmptyResponse;

    std::optional<bool> restart = {};
};

/// Replaces all the breakpoints of a file.
struct SetBreakpointsRequest {
    static constexpr std::string_view command = "setBreakpoints";
    using Response = SetBreakpointsResponse;

    Source source;
    std::vector<SourceBreakpoint> breakpoints = {};
    std::optional<bool> sourceModified = {};
};

struct SetExceptionBreakpointsRequest {
    static constexpr std::string_view command = "setExceptionBreakpoints";
    using Response = SetExceptionBreakpointsResponse;

    /// From Capabilities::exceptionBreakpointFilters.
    std::vector<std::string> filters = {};
};

struct ContinueRequest {
    static constexpr std::string_view command = "continue";
    using Response = ContinueResponse;

    Integer threadId = 0;
    std::optional<bool> singleThread = {};
};

/// Step over.
struct NextRequest {
    static constexpr std::string_view command = "next";
    using Response = EmptyResponse;

    Integer threadId = 0;
    std::optional<bool> singleThread = {};
    std::optional<std::string> granularity = {};
};

struct StepInRequest {
    static constexpr std::string_view command = "stepIn";
    using Response = EmptyResponse;

    Integer threadId = 0;
    std::optional<bool> singleThread = {};
    std::optional<std::string> granularity = {};
};

struct StepOutRequest {
    static constexpr std::string_view command = "stepOut";
    using Response = EmptyResponse;

    Integer threadId = 0;
    std::optional<bool> singleThread = {};
    std::optional<std::string> granularity = {};
};

struct PauseRequest {
    static constexpr std::string_view command = "pause";
    using Response = EmptyResponse;

    Integer threadId = 0;
};

struct ThreadsRequest {
    static constexpr std::string_view command = "threads";
    using Response = ThreadsResponse;
};

struct StackTraceRequest {
    static constexpr std::string_view command = "stackTrace";
    using Response = StackTraceResponse;

    Integer threadId = 0;
    std::optional<Integer> startFrame = {};
    std::optional<Integer> levels = {};
};

struct ScopesRequest {
    static constexpr std::string_view command = "scopes";
    using Response = ScopesResponse;

    Integer frameId = 0;
};

struct VariablesRequest {
    static constexpr std::string_view command = "variables";
    using Response = VariablesResponse;

    Integer variablesReference = 0;
    std::optional<std::string> filter = {};
    std::optional<Integer> start = {};
    std::optional<Integer> count = {};
};

struct EvaluateRequest {
    static constexpr std::string_view command = "evaluate";
    using Response = EvaluateResponse;

    std::string expression = {};
    std::optional<Integer> frameId = {};
    /// "watch", "hover", "repl", "variables" or "clipboard".
    std::optional<std::string> context = {};
};

// Events

/// The adapter is ready to get breakpoints.
struct InitializedEvent {
    static constexpr std::string_view event = "initialized";
};

struct StoppedEvent {
    static constexpr std::string_view event = "stopped";

    /// "breakpoint", "step", "exception", "pause", "entry", or others.
    std::string reason;
    std::optional<std::string> description;
    std::optional<Integer> threadId;
    std::optional<bool> preserveFocusHint;
    std::optional<std::string> text;
    std::optional<bool> allThreadsStopped;
    std::optional<std::vector<Integer>> hitBreakpointIds;
};

struct ContinuedEvent {
    static constexpr std::string_view event = "continued";

    Integer threadId = 0;
    std::optional<bool> allThreadsContinued;
};

struct ExitedEvent {
    static constexpr std::string_view event = "exited";

    Integer exitCode = 0;
};

/// The debugging session ended. The program may still be running.
struct TerminatedEvent {
    static constexpr std::string_view event = "terminated";

    std::optional<json> restart;
};

struct ThreadEvent {
    static constexpr std::string_view event = "thread";

    /// "started", "exited", or others.
    std::string reason;
    Integer threadId = 0;
};

struct OutputEvent {
    static constexpr std::string_view event = "output";

    /// "console" (also when missing), "important", "stdout", "stderr", "telemetry", or others.
    std::optional<std::string> category;
    std::string output;
    std::optional<std::string> group;
    std::optional<Integer> variablesReference;
    std::optional<Source> source;
    std::optional<Integer> line;
    std::optional<Integer> column;
};

struct BreakpointEvent {
    static constexpr std::string_view event = "breakpoint";

    /// "changed", "new", "removed", or others.
    std::string reason;
    Breakpoint breakpoint;
};

struct ProcessEvent {
    static constexpr std::string_view event = "process";

    std::string name;
    std::optional<Integer> systemProcessId;
    std::optional<bool> isLocalProcess;
    std::optional<std::string> startMethod;
};

struct CapabilitiesEvent {
    static constexpr std::string_view event = "capabilities";

    /// Contains only the capabilities which changed.
    Capabilities capabilities;
};

// Conversion to and from JSON. from_json() throws an exception, which has the name of the field,
// if a mandatory field is missing, or if a field has the wrong type.

#define DAP_DECLARE_JSON(Type)                                                                     \
    void to_json(json &j, const Type &value);                                                      \
    void from_json(const json &j, Type &value);

#define DAP_FOR_EACH_TYPE(DO)                                                                      \
    DO(Source)                                                                                     \
    DO(SourceBreakpoint)                                                                           \
    DO(Breakpoint)                                                                                 \
    DO(Thread)                                                                                     \
    DO(StackFrame)                                                                                 \
    DO(Scope)                                                                                      \
    DO(Variable)                                                                                   \
    DO(ExceptionBreakpointsFilter)                                                                 \
    DO(Capabilities)                                                                               \
    DO(EmptyResponse)                                                                              \
    DO(SetBreakpointsResponse)                                                                     \
    DO(SetExceptionBreakpointsResponse)                                                            \
    DO(ContinueResponse)                                                                           \
    DO(ThreadsResponse)                                                                            \
    DO(StackTraceResponse)                                                                         \
    DO(ScopesResponse)                                                                             \
    DO(VariablesResponse)                                                                          \
    DO(EvaluateResponse)                                                                           \
    DO(InitializeRequest)                                                                          \
    DO(ConfigurationDoneRequest)                                                                   \
    DO(DisconnectRequest)                                                                          \
    DO(TerminateRequest)                                                                           \
    DO(SetBreakpointsRequest)                                                                      \
    DO(SetExceptionBreakpointsRequest)                                                             \
    DO(ContinueRequest)                                                                            \
    DO(NextRequest)                                                                                \
    DO(StepInRequest)                                                                              \
    DO(StepOutRequest)                                                                             \
    DO(PauseRequest)                                                                               \
    DO(ThreadsRequest)                                                                             \
    DO(StackTraceRequest)                                                                          \
    DO(ScopesRequest)                                                                              \
    DO(VariablesRequest)                                                                           \
    DO(EvaluateRequest)                                                                            \
    DO(InitializedEvent)                                                                           \
    DO(StoppedEvent)                                                                               \
    DO(ContinuedEvent)                                                                             \
    DO(ExitedEvent)                                                                                \
    DO(TerminatedEvent)                                                                            \
    DO(ThreadEvent)                                                                                \
    DO(OutputEvent)                                                                                \
    DO(BreakpointEvent)                                                                            \
    DO(ProcessEvent)                                                                               \
    DO(CapabilitiesEvent)

DAP_FOR_EACH_TYPE(DAP_DECLARE_JSON)
DAP_DECLARE_JSON(LaunchRequest)

#undef DAP_DECLARE_JSON

} // namespace dap
