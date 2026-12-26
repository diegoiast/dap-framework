#include "dap/types.h"

#include <stdexcept>
#include <tuple>

namespace dap {

namespace {

// Each type has a list of its fields, which is used both for reading and for writing

template <typename Type, typename Member> struct Field {
    const char *name;
    Member Type::*member;
    bool isMandatory;
};

template <typename Type, typename Member>
constexpr auto field(const char *name, Member Type::*member) {
    return Field<Type, Member>{name, member, false};
}

template <typename Type, typename Member>
constexpr auto mandatory(const char *name, Member Type::*member) {
    return Field<Type, Member>{name, member, true};
}

constexpr auto fields(const Source *) {
    return std::tuple(field("name", &Source::name), field("path", &Source::path),
                      field("sourceReference", &Source::sourceReference),
                      field("presentationHint", &Source::presentationHint),
                      field("origin", &Source::origin), field("adapterData", &Source::adapterData));
}

constexpr auto fields(const SourceBreakpoint *) {
    return std::tuple(mandatory("line", &SourceBreakpoint::line),
                      field("column", &SourceBreakpoint::column),
                      field("condition", &SourceBreakpoint::condition),
                      field("hitCondition", &SourceBreakpoint::hitCondition),
                      field("logMessage", &SourceBreakpoint::logMessage));
}

constexpr auto fields(const Breakpoint *) {
    return std::tuple(field("id", &Breakpoint::id), field("verified", &Breakpoint::verified),
                      field("message", &Breakpoint::message), field("source", &Breakpoint::source),
                      field("line", &Breakpoint::line), field("column", &Breakpoint::column),
                      field("endLine", &Breakpoint::endLine),
                      field("endColumn", &Breakpoint::endColumn),
                      field("reason", &Breakpoint::reason));
}

constexpr auto fields(const Thread *) {
    return std::tuple(mandatory("id", &Thread::id), mandatory("name", &Thread::name));
}

constexpr auto fields(const StackFrame *) {
    return std::tuple(
        mandatory("id", &StackFrame::id), mandatory("name", &StackFrame::name),
        field("source", &StackFrame::source), mandatory("line", &StackFrame::line),
        field("column", &StackFrame::column), field("endLine", &StackFrame::endLine),
        field("endColumn", &StackFrame::endColumn),
        field("instructionPointerReference", &StackFrame::instructionPointerReference),
        field("presentationHint", &StackFrame::presentationHint));
}

constexpr auto fields(const Scope *) {
    return std::tuple(
        mandatory("name", &Scope::name), field("presentationHint", &Scope::presentationHint),
        mandatory("variablesReference", &Scope::variablesReference),
        field("namedVariables", &Scope::namedVariables),
        field("indexedVariables", &Scope::indexedVariables), field("expensive", &Scope::expensive));
}

constexpr auto fields(const Variable *) {
    return std::tuple(mandatory("name", &Variable::name), mandatory("value", &Variable::value),
                      field("type", &Variable::type),
                      field("evaluateName", &Variable::evaluateName),
                      field("variablesReference", &Variable::variablesReference),
                      field("namedVariables", &Variable::namedVariables),
                      field("indexedVariables", &Variable::indexedVariables),
                      field("memoryReference", &Variable::memoryReference));
}

constexpr auto fields(const ExceptionBreakpointsFilter *) {
    return std::tuple(
        mandatory("filter", &ExceptionBreakpointsFilter::filter),
        mandatory("label", &ExceptionBreakpointsFilter::label),
        field("description", &ExceptionBreakpointsFilter::description),
        field("default", &ExceptionBreakpointsFilter::enabledByDefault),
        field("supportsCondition", &ExceptionBreakpointsFilter::supportsCondition),
        field("conditionDescription", &ExceptionBreakpointsFilter::conditionDescription));
}

constexpr auto fields(const Capabilities *) {
    return std::tuple(
        field("supportsConfigurationDoneRequest", &Capabilities::supportsConfigurationDoneRequest),
        field("supportsFunctionBreakpoints", &Capabilities::supportsFunctionBreakpoints),
        field("supportsConditionalBreakpoints", &Capabilities::supportsConditionalBreakpoints),
        field("supportsHitConditionalBreakpoints",
              &Capabilities::supportsHitConditionalBreakpoints),
        field("supportsLogPoints", &Capabilities::supportsLogPoints),
        field("supportsDataBreakpoints", &Capabilities::supportsDataBreakpoints),
        field("supportsInstructionBreakpoints", &Capabilities::supportsInstructionBreakpoints),
        field("supportsBreakpointLocationsRequest",
              &Capabilities::supportsBreakpointLocationsRequest),
        field("exceptionBreakpointFilters", &Capabilities::exceptionBreakpointFilters),
        field("supportsExceptionInfoRequest", &Capabilities::supportsExceptionInfoRequest),
        field("supportsEvaluateForHovers", &Capabilities::supportsEvaluateForHovers),
        field("supportsSetVariable", &Capabilities::supportsSetVariable),
        field("supportsSetExpression", &Capabilities::supportsSetExpression),
        field("supportsCompletionsRequest", &Capabilities::supportsCompletionsRequest),
        field("supportsStepBack", &Capabilities::supportsStepBack),
        field("supportsSteppingGranularity", &Capabilities::supportsSteppingGranularity),
        field("supportsRestartRequest", &Capabilities::supportsRestartRequest),
        field("supportsTerminateRequest", &Capabilities::supportsTerminateRequest),
        field("supportTerminateDebuggee", &Capabilities::supportTerminateDebuggee),
        field("supportsDelayedStackTraceLoading", &Capabilities::supportsDelayedStackTraceLoading),
        field("supportsModulesRequest", &Capabilities::supportsModulesRequest),
        field("supportsLoadedSourcesRequest", &Capabilities::supportsLoadedSourcesRequest),
        field("supportsReadMemoryRequest", &Capabilities::supportsReadMemoryRequest),
        field("supportsWriteMemoryRequest", &Capabilities::supportsWriteMemoryRequest),
        field("supportsDisassembleRequest", &Capabilities::supportsDisassembleRequest),
        field("supportsCancelRequest", &Capabilities::supportsCancelRequest),
        field("supportsANSIStyling", &Capabilities::supportsANSIStyling));
}

constexpr auto fields(const EmptyResponse *) { return std::tuple(); }

constexpr auto fields(const SetBreakpointsResponse *) {
    return std::tuple(mandatory("breakpoints", &SetBreakpointsResponse::breakpoints));
}

constexpr auto fields(const SetExceptionBreakpointsResponse *) {
    return std::tuple(field("breakpoints", &SetExceptionBreakpointsResponse::breakpoints));
}

constexpr auto fields(const ContinueResponse *) {
    return std::tuple(field("allThreadsContinued", &ContinueResponse::allThreadsContinued));
}

constexpr auto fields(const ThreadsResponse *) {
    return std::tuple(mandatory("threads", &ThreadsResponse::threads));
}

constexpr auto fields(const StackTraceResponse *) {
    return std::tuple(mandatory("stackFrames", &StackTraceResponse::stackFrames),
                      field("totalFrames", &StackTraceResponse::totalFrames));
}

constexpr auto fields(const ScopesResponse *) {
    return std::tuple(mandatory("scopes", &ScopesResponse::scopes));
}

constexpr auto fields(const VariablesResponse *) {
    return std::tuple(mandatory("variables", &VariablesResponse::variables));
}

constexpr auto fields(const EvaluateResponse *) {
    return std::tuple(mandatory("result", &EvaluateResponse::result),
                      field("type", &EvaluateResponse::type),
                      field("variablesReference", &EvaluateResponse::variablesReference),
                      field("namedVariables", &EvaluateResponse::namedVariables),
                      field("indexedVariables", &EvaluateResponse::indexedVariables),
                      field("memoryReference", &EvaluateResponse::memoryReference));
}

constexpr auto fields(const InitializeRequest *) {
    return std::tuple(
        field("clientID", &InitializeRequest::clientID),
        field("clientName", &InitializeRequest::clientName),
        field("adapterID", &InitializeRequest::adapterID),
        field("locale", &InitializeRequest::locale),
        field("linesStartAt1", &InitializeRequest::linesStartAt1),
        field("columnsStartAt1", &InitializeRequest::columnsStartAt1),
        field("pathFormat", &InitializeRequest::pathFormat),
        field("supportsVariableType", &InitializeRequest::supportsVariableType),
        field("supportsVariablePaging", &InitializeRequest::supportsVariablePaging),
        field("supportsRunInTerminalRequest", &InitializeRequest::supportsRunInTerminalRequest),
        field("supportsANSIStyling", &InitializeRequest::supportsANSIStyling));
}

constexpr auto fields(const ConfigurationDoneRequest *) { return std::tuple(); }

constexpr auto fields(const DisconnectRequest *) {
    return std::tuple(field("restart", &DisconnectRequest::restart),
                      field("terminateDebuggee", &DisconnectRequest::terminateDebuggee));
}

constexpr auto fields(const TerminateRequest *) {
    return std::tuple(field("restart", &TerminateRequest::restart));
}

constexpr auto fields(const SetBreakpointsRequest *) {
    return std::tuple(field("source", &SetBreakpointsRequest::source),
                      field("breakpoints", &SetBreakpointsRequest::breakpoints),
                      field("sourceModified", &SetBreakpointsRequest::sourceModified));
}

constexpr auto fields(const SetExceptionBreakpointsRequest *) {
    return std::tuple(field("filters", &SetExceptionBreakpointsRequest::filters));
}

constexpr auto fields(const ContinueRequest *) {
    return std::tuple(field("threadId", &ContinueRequest::threadId),
                      field("singleThread", &ContinueRequest::singleThread));
}

constexpr auto fields(const NextRequest *) {
    return std::tuple(field("threadId", &NextRequest::threadId),
                      field("singleThread", &NextRequest::singleThread),
                      field("granularity", &NextRequest::granularity));
}

constexpr auto fields(const StepInRequest *) {
    return std::tuple(field("threadId", &StepInRequest::threadId),
                      field("singleThread", &StepInRequest::singleThread),
                      field("granularity", &StepInRequest::granularity));
}

constexpr auto fields(const StepOutRequest *) {
    return std::tuple(field("threadId", &StepOutRequest::threadId),
                      field("singleThread", &StepOutRequest::singleThread),
                      field("granularity", &StepOutRequest::granularity));
}

constexpr auto fields(const PauseRequest *) {
    return std::tuple(field("threadId", &PauseRequest::threadId));
}

constexpr auto fields(const ThreadsRequest *) { return std::tuple(); }

constexpr auto fields(const StackTraceRequest *) {
    return std::tuple(field("threadId", &StackTraceRequest::threadId),
                      field("startFrame", &StackTraceRequest::startFrame),
                      field("levels", &StackTraceRequest::levels));
}

constexpr auto fields(const ScopesRequest *) {
    return std::tuple(field("frameId", &ScopesRequest::frameId));
}

constexpr auto fields(const VariablesRequest *) {
    return std::tuple(field("variablesReference", &VariablesRequest::variablesReference),
                      field("filter", &VariablesRequest::filter),
                      field("start", &VariablesRequest::start),
                      field("count", &VariablesRequest::count));
}

constexpr auto fields(const EvaluateRequest *) {
    return std::tuple(field("expression", &EvaluateRequest::expression),
                      field("frameId", &EvaluateRequest::frameId),
                      field("context", &EvaluateRequest::context));
}

constexpr auto fields(const InitializedEvent *) { return std::tuple(); }

constexpr auto fields(const StoppedEvent *) {
    return std::tuple(mandatory("reason", &StoppedEvent::reason),
                      field("description", &StoppedEvent::description),
                      field("threadId", &StoppedEvent::threadId),
                      field("preserveFocusHint", &StoppedEvent::preserveFocusHint),
                      field("text", &StoppedEvent::text),
                      field("allThreadsStopped", &StoppedEvent::allThreadsStopped),
                      field("hitBreakpointIds", &StoppedEvent::hitBreakpointIds));
}

constexpr auto fields(const ContinuedEvent *) {
    return std::tuple(mandatory("threadId", &ContinuedEvent::threadId),
                      field("allThreadsContinued", &ContinuedEvent::allThreadsContinued));
}

constexpr auto fields(const ExitedEvent *) {
    return std::tuple(mandatory("exitCode", &ExitedEvent::exitCode));
}

constexpr auto fields(const TerminatedEvent *) {
    return std::tuple(field("restart", &TerminatedEvent::restart));
}

constexpr auto fields(const ThreadEvent *) {
    return std::tuple(mandatory("reason", &ThreadEvent::reason),
                      mandatory("threadId", &ThreadEvent::threadId));
}

constexpr auto fields(const OutputEvent *) {
    return std::tuple(field("category", &OutputEvent::category),
                      mandatory("output", &OutputEvent::output),
                      field("group", &OutputEvent::group),
                      field("variablesReference", &OutputEvent::variablesReference),
                      field("source", &OutputEvent::source), field("line", &OutputEvent::line),
                      field("column", &OutputEvent::column));
}

constexpr auto fields(const BreakpointEvent *) {
    return std::tuple(mandatory("reason", &BreakpointEvent::reason),
                      mandatory("breakpoint", &BreakpointEvent::breakpoint));
}

constexpr auto fields(const ProcessEvent *) {
    return std::tuple(field("name", &ProcessEvent::name),
                      field("systemProcessId", &ProcessEvent::systemProcessId),
                      field("isLocalProcess", &ProcessEvent::isLocalProcess),
                      field("startMethod", &ProcessEvent::startMethod));
}

constexpr auto fields(const CapabilitiesEvent *) {
    return std::tuple(mandatory("capabilities", &CapabilitiesEvent::capabilities));
}

template <typename Value> void writeField(json &j, const char *name, const Value &value) {
    j[name] = value;
}

template <typename Value>
void writeField(json &j, const char *name, const std::optional<Value> &value) {
    if (value) {
        j[name] = *value;
    }
}

template <typename Value> void readValue(const json &j, Value &value) { j.get_to(value); }

template <typename Value> void readValue(const json &j, std::optional<Value> &value) {
    value = j.get<Value>();
}

template <typename Type, typename Member>
void readField(const json &j, Type &value, const Field<Type, Member> &field) {
    auto it = j.find(field.name);
    if (it == j.end() || it->is_null()) {
        if (field.isMandatory) {
            throw std::runtime_error(std::string("missing field: ") + field.name);
        }
        return;
    }
    try {
        readValue(*it, value.*field.member);
    } catch (const std::exception &e) {
        throw std::runtime_error(std::string(field.name) + ": " + e.what());
    }
}

template <typename Type> void write(json &j, const Type &value) {
    j = json::object();
    std::apply([&](const auto &...field) { (writeField(j, field.name, value.*field.member), ...); },
               fields(&value));
}

template <typename Type> void read(const json &j, Type &value) {
    if (!j.is_object()) {
        throw std::runtime_error("not a JSON object");
    }
    std::apply([&](const auto &...field) { (readField(j, value, field), ...); }, fields(&value));
}

} // namespace

#define DAP_DEFINE_JSON(Type)                                                                      \
    void to_json(json &j, const Type &value) { write(j, value); }                                  \
    void from_json(const json &j, Type &value) { read(j, value); }

DAP_FOR_EACH_TYPE(DAP_DEFINE_JSON)

void to_json(json &j, const LaunchRequest &value) {
    j = value.arguments.is_null() ? json::object() : value.arguments;
}

void from_json(const json &j, LaunchRequest &value) { value.arguments = j; }

} // namespace dap
