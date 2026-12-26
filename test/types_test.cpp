#include "dap/types.h"
#include "test.h"

using dap::json;

namespace {

template <typename T> T parse(const char *text) { return json::parse(text).get<T>(); }

template <typename T> std::string errorOf(const char *text) {
    try {
        parse<T>(text);
    } catch (const std::exception &e) {
        return e.what();
    }
    return "no error";
}

// Reading and writing back gives the same JSON
template <typename T> void checkRoundTrip(const char *text) {
    CHECK_EQUAL(json(parse<T>(text)), json::parse(text));
}

} // namespace

TEST(roundTrip) {
    checkRoundTrip<dap::StackTraceResponse>(R"({"stackFrames": [{"id": 1, "name": "main",
        "source": {"name": "a.cpp", "path": "/a.cpp", "sourceReference": 0, "origin": "o",
        "presentationHint": "normal", "adapterData": {"any": [1, null]}}, "line": 5,
        "column": 2, "endLine": 6, "endColumn": 3, "instructionPointerReference": "0x1",
        "presentationHint": "normal"}], "totalFrames": 1})");
    checkRoundTrip<dap::SetBreakpointsRequest>(R"({"source": {"path": "/a.cpp"},
        "breakpoints": [{"line": 1, "column": 2, "condition": "a", "hitCondition": "b",
        "logMessage": "c"}, {"line": 3}], "sourceModified": false})");
    checkRoundTrip<dap::StoppedEvent>(R"({"reason": "step", "description": "d", "threadId": 1,
        "preserveFocusHint": true, "text": "t", "allThreadsStopped": true,
        "hitBreakpointIds": [1, 2]})");
    checkRoundTrip<dap::Capabilities>(R"({"supportsConditionalBreakpoints": true,
        "supportsLogPoints": false, "exceptionBreakpointFilters": [{"filter": "f", "label": "l",
        "description": "d", "default": true, "supportsCondition": true,
        "conditionDescription": "c"}]})");
    checkRoundTrip<dap::BreakpointEvent>(R"({"reason": "changed", "breakpoint": {"id": 1,
        "verified": true, "message": "m", "source": {"path": "/a"}, "line": 1, "column": 2,
        "endLine": 3, "endColumn": 4, "reason": "pending"}})");
    checkRoundTrip<dap::VariablesResponse>(R"({"variables": [{"name": "a", "value": "1",
        "type": "int", "evaluateName": "a", "variablesReference": 5, "namedVariables": 1,
        "indexedVariables": 2, "memoryReference": "0x2"}]})");
    checkRoundTrip<dap::OutputEvent>(R"({"category": "stdout", "output": "text", "group": "start",
        "variablesReference": 1, "source": {}, "line": 1, "column": 1})");
}

TEST(fieldsWhichAreNotSetAreNotWritten) {
    CHECK_EQUAL(json(dap::StackTraceRequest{.threadId = 1}), json::parse(R"({"threadId": 1})"));
    CHECK_EQUAL(json(dap::ConfigurationDoneRequest{}), json::object());
}

TEST(initializeAsksForLinesFrom1) {
    auto j = json(dap::InitializeRequest{.adapterID = "gdb"});
    CHECK_EQUAL(j["linesStartAt1"], true);
    CHECK_EQUAL(j["columnsStartAt1"], true);
    CHECK_EQUAL(j["pathFormat"], "path");
}

TEST(noBreakpointsIsAnEmptyList) {
    // This is how all the breakpoints of a file are removed, so it must be sent
    CHECK_EQUAL(json(dap::SetBreakpointsRequest{})["breakpoints"], json::array());
}

TEST(nullIsAMissingField) {
    auto event = parse<dap::StoppedEvent>(
        R"({"reason": "step", "text": null, "threadId": null, "hitBreakpointIds": null})");
    CHECK(!event.text);
    CHECK(!event.threadId);
    CHECK(!event.hitBreakpointIds);
}

TEST(frameWithoutSource) {
    auto frame = parse<dap::StackFrame>(R"({"id": 1, "name": "ntdll", "line": 0, "column": 0})");
    CHECK(!frame.source);
    frame = parse<dap::StackFrame>(R"({"id": 1, "name": "ntdll", "line": 0, "source": null})");
    CHECK(!frame.source);
}

TEST(missingFieldsWithADefault) {
    CHECK_EQUAL(parse<dap::StackFrame>(R"({"id": 1, "name": "f", "line": 2})").column, 0);
    CHECK_EQUAL(parse<dap::Variable>(R"({"name": "a", "value": "1"})").variablesReference, 0);
    CHECK_EQUAL(parse<dap::Breakpoint>("{}").verified, false);
    CHECK_EQUAL(parse<dap::Thread>(R"({"id": 2})").name, "");
}

TEST(unknownFieldsAndValues) {
    auto event = parse<dap::StoppedEvent>(R"({"reason": "signal received", "new": {"a": 1}})");
    CHECK_EQUAL(event.reason, "signal received");
}

TEST(bigNumbers) {
    auto scope = parse<dap::Scope>(R"({"name": "Locals", "variablesReference": 4294967296})");
    CHECK_EQUAL(scope.variablesReference, dap::Integer(4294967296));
}

TEST(errorsHaveTheNameOfTheField) {
    CHECK_EQUAL(errorOf<dap::Scope>(R"({"variablesReference": 1})"), "missing field: name");
    CHECK_EQUAL(errorOf<dap::Thread>(R"({"id": null, "name": "a"})"), "missing field: id");
    CHECK_EQUAL(errorOf<dap::Thread>("[]"), "not a JSON object");
    CHECK_EQUAL(errorOf<dap::StackTraceResponse>(R"({"stackFrames": [{"id": 1}]})"),
                "stackFrames: missing field: name");
    CHECK(errorOf<dap::Thread>(R"({"id": "1", "name": "a"})").starts_with("id: "));
}

TEST(launchArgumentsAreSentAsIs) {
    auto arguments = json::parse(R"({"program": "a", "stopOnEntry": true, "env": ["A=1"]})");
    CHECK_EQUAL(json(dap::LaunchRequest{arguments}), arguments);
    CHECK_EQUAL(json(dap::LaunchRequest{}), json::object());
    CHECK_EQUAL(json(dap::LaunchRequest{json()}), json::object());
}

TEST_MAIN()
