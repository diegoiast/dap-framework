#include "dap/client.h"
#include "test.h"

using dap::json;

namespace {

// A client, and an adapter which is played by the test
struct Session {
    dap::Client client = dap::Client([this](std::string_view bytes) { sent.append(bytes); });
    dap::MessageReader sent;
    std::vector<std::string> errors;

    Session() {
        client.onProtocolError([this](const std::string &error) { errors.push_back(error); });
    }

    json nextSent() {
        auto message = sent.next();
        return message ? json::parse(*message) : json();
    }

    void receive(const std::string &message) {
        client.receive("Content-Length: " + std::to_string(message.size()) + "\r\n\r\n" + message);
    }

    void respond(int seq, const std::string &body) {
        receive(R"({"seq": 1, "type": "response", "success": true, "command": "x",
                "request_seq": )" +
                std::to_string(seq) + R"(, "body": )" + body + "}");
    }

    void fail(int seq, const std::string &fields) {
        receive(R"({"seq": 1, "type": "response", "success": false, "command": "launch",
                "request_seq": )" +
                std::to_string(seq) + fields + "}");
    }
};

std::string launchError(const std::string &fields) {
    auto session = Session();
    auto message = std::string("not called");
    session.client.send(dap::LaunchRequest{}, [&](const auto &result) {
        CHECK(!result);
        CHECK(result.error().kind == dap::Error::Kind::Rejected);
        message = result.error().message;
    });
    session.fail(1, fields);
    return message;
}

} // namespace

TEST(sendsARequest) {
    auto session = Session();
    session.client.send(dap::StackTraceRequest{.threadId = 7});
    CHECK_EQUAL(session.nextSent(), json::parse(R"({"seq": 1, "type": "request",
        "command": "stackTrace", "arguments": {"threadId": 7}})"));
    session.client.send(dap::ThreadsRequest{});
    CHECK_EQUAL(session.nextSent()["seq"], 2);
}

TEST(getsAResponse) {
    auto session = Session();
    auto name = std::string();
    session.client.send(dap::ThreadsRequest{},
                        [&](const auto &result) { name = result->threads.at(0).name; });
    session.respond(1, R"({"threads": [{"id": 1, "name": "main"}]})");
    CHECK_EQUAL(name, "main");
}

TEST(responsesInAnotherOrder) {
    auto session = Session();
    auto order = std::string();
    session.client.send(dap::ScopesRequest{.frameId = 1},
                        [&](const auto &result) { order += "1" + result->scopes.at(0).name; });
    session.client.send(dap::ScopesRequest{.frameId = 2},
                        [&](const auto &result) { order += "2" + result->scopes.at(0).name; });
    session.respond(2, R"({"scopes": [{"name": "b", "variablesReference": 1}]})");
    session.respond(1, R"({"scopes": [{"name": "a", "variablesReference": 1}]})");
    CHECK_EQUAL(order, "2b1a");
}

TEST(responseWithoutABody) {
    auto session = Session();
    auto calls = 0;
    auto count = [&](const auto &result) { calls += result ? 1 : 100; };
    session.client.send(dap::ConfigurationDoneRequest{}, count);
    session.client.send(dap::ConfigurationDoneRequest{}, count);
    session.receive(R"({"type": "response", "request_seq": 1, "success": true})");
    session.receive(R"({"type": "response", "request_seq": 2, "success": true, "body": null})");
    CHECK_EQUAL(calls, 2);
}

TEST(errorTexts) {
    CHECK_EQUAL(launchError(R"(, "message": "short")"), "short");
    CHECK_EQUAL(launchError(R"(, "message": "short", "body": {"error": {"id": 1,
        "format": "No file {path} in {dir}: {other}", "variables": {"path": "a", "dir": "b"}}})"),
                "No file a in b: {other}");
    CHECK_EQUAL(launchError(R"(, "message": "short", "body": {"error": {"id": 1,
        "format": "struct {"}})"),
                "struct {");
}

TEST(errorWithoutATextIsStillAnswered) {
    CHECK_EQUAL(launchError(""), "The request failed: launch");
    CHECK_EQUAL(launchError(R"(, "message": null, "body": null)"), "The request failed: launch");
}

TEST(brokenResponseIsAnError) {
    auto session = Session();
    auto message = std::string();
    session.client.send(dap::ThreadsRequest{}, [&](const auto &result) {
        CHECK(!result);
        CHECK(result.error().kind == dap::Error::Kind::InvalidResponse);
        message = result.error().message;
    });
    session.respond(1, R"({"threads": [{"name": "main"}]})");
    CHECK_EQUAL(message, "threads: missing field: id");
}

TEST(responseWithoutSuccessIsAnError) {
    auto session = Session();
    auto calls = 0;
    session.client.send(dap::ThreadsRequest{}, [&](const auto &result) {
        CHECK(!result);
        calls++;
    });
    session.receive(R"({"type": "response", "request_seq": 1})");
    CHECK_EQUAL(calls, 1);
}

TEST(aResponseIsUsedOnce) {
    auto session = Session();
    auto calls = 0;
    session.client.send(dap::PauseRequest{}, [&](const auto &) { calls++; });
    session.respond(1, "{}");
    session.respond(1, "{}");
    session.respond(50, "{}");
    CHECK_EQUAL(calls, 1);
    CHECK_EQUAL(session.errors.size(), std::size_t(2));
}

TEST(closeAnswersAllTheRequests) {
    auto session = Session();
    auto closed = 0;
    auto handler = [&](const auto &result) {
        CHECK(!result);
        closed += result.error().kind == dap::Error::Kind::Closed;
    };
    session.client.send(dap::ThreadsRequest{}, handler);
    session.client.send(dap::LaunchRequest{}, handler);
    session.client.send(dap::PauseRequest{});
    session.client.close();
    CHECK_EQUAL(closed, 2);
    session.client.close();
    CHECK_EQUAL(closed, 2);

    session.client.send(dap::ThreadsRequest{}, handler);
    CHECK_EQUAL(closed, 3);
}

TEST(nothingIsReceivedAfterClose) {
    auto session = Session();
    auto calls = 0;
    session.client.on<dap::InitializedEvent>([&](const auto &) {
        calls++;
        session.client.close();
    });
    auto event = std::string(R"({"type":"event","event":"initialized"})");
    auto bytes = "Content-Length: " + std::to_string(event.size()) + "\r\n\r\n" + event;
    session.client.receive(bytes + bytes);
    session.client.receive(bytes);
    CHECK_EQUAL(calls, 1);
}

TEST(handlersCanSend) {
    auto session = Session();
    auto done = false;
    session.client.send(dap::ThreadsRequest{}, [&](const auto &) {
        session.client.send(dap::PauseRequest{}, [&](const auto &) { done = true; });
    });
    session.respond(1, R"({"threads": []})");
    session.respond(2, "{}");
    CHECK(done);
}

TEST(handlersCanSendWhileClosing) {
    auto session = Session();
    auto calls = 0;
    session.client.send(dap::ThreadsRequest{}, [&](const auto &) {
        session.client.send(dap::PauseRequest{}, [&](const auto &) { calls++; });
    });
    session.client.close();
    CHECK_EQUAL(calls, 1);
}

TEST(handlersCanReceive) {
    // This happens in a GUI when a handler opens a dialog
    auto session = Session();
    auto order = std::string();
    session.client.on<dap::StoppedEvent>([&](const auto &event) {
        order += event.reason;
        if (event.reason == "a") {
            session.receive(R"({"type": "event", "event": "stopped", "body": {"reason": "b"}})");
        }
    });
    session.receive(R"({"type": "event", "event": "stopped", "body": {"reason": "a"}})");
    CHECK_EQUAL(order, "ab");
}

TEST(handlersCanReplaceThemselves) {
    auto session = Session();
    auto order = std::string();
    session.client.on<dap::InitializedEvent>([&](const auto &) {
        session.client.on<dap::InitializedEvent>([&](const auto &) { order += "2"; });
        order += "1";
    });
    session.receive(R"({"type": "event", "event": "initialized"})");
    session.receive(R"({"type": "event", "event": "initialized"})");
    CHECK_EQUAL(order, "12");
}

TEST(exceptionsOfHandlersAreNotHidden) {
    auto session = Session();
    session.client.on<dap::InitializedEvent>(
        [](const auto &) { throw std::runtime_error("from the handler"); });
    auto text = std::string();
    try {
        session.receive(R"({"type": "event", "event": "initialized"})");
    } catch (const std::exception &e) {
        text = e.what();
    }
    CHECK_EQUAL(text, "from the handler");
    CHECK(session.errors.empty());
}

TEST(eventsBeforeInitializeIsAnswered) {
    auto session = Session();
    auto output = std::string();
    session.client.on<dap::OutputEvent>([&](const auto &event) { output = event.output; });
    session.client.send(dap::InitializeRequest{.adapterID = "x"});
    session.receive(R"({"type": "event", "event": "output", "body": {"output": "hello"}})");
    CHECK_EQUAL(output, "hello");
}

TEST(eventWithoutABody) {
    auto session = Session();
    auto calls = 0;
    session.client.on<dap::TerminatedEvent>([&](const auto &) { calls++; });
    session.receive(R"({"seq": 1, "type": "event", "event": "terminated"})");
    session.receive(R"({"seq": 2, "type": "event", "event": "terminated", "body": null})");
    CHECK_EQUAL(calls, 2);
}

TEST(otherEvents) {
    auto session = Session();
    auto text = std::string();
    session.receive(R"({"type": "event", "event": "module", "body": {}})");
    session.client.onOtherEvent(
        [&](const std::string &name, const json &body) { text = name + body.dump(); });
    session.receive(R"({"type": "event", "event": "module", "body": {"a": 1}})");
    CHECK_EQUAL(text, R"(module{"a":1})");
    CHECK(session.errors.empty());
}

TEST(brokenMessagesDoNotEndTheSession) {
    auto session = Session();
    auto calls = 0;
    session.client.on<dap::StoppedEvent>([&](const auto &) { calls++; });
    for (auto broken : {"", "{", "[]", "1", "{}", R"({"type": 5})", R"({"type": "response"})",
                        R"({"type": "event", "event": "stopped"})",
                        R"({"type": "event", "event": "stopped", "body": []})"}) {
        session.receive(broken);
    }
    CHECK_EQUAL(session.errors.size(), std::size_t(9));
    CHECK_EQUAL(calls, 0);
    session.receive(R"({"type": "event", "event": "stopped", "body": {"reason": "step"}})");
    CHECK_EQUAL(calls, 1);
}

TEST(badUtf8) {
    auto session = Session();
    auto output = std::string();
    session.client.on<dap::OutputEvent>([&](const auto &event) { output = event.output; });
    session.receive(
        "{\"type\": \"event\", \"event\": \"output\", \"body\": {\"output\": \"a\xFF\"}}");
    CHECK_EQUAL(output, "a\xEF\xBF\xBD");

    session.client.send(dap::EvaluateRequest{.expression = "b\xFF"});
    CHECK_EQUAL(session.nextSent()["arguments"]["expression"], "b\xEF\xBF\xBD");
}

TEST(unknownRequestsOfTheAdapterAreRejected) {
    auto session = Session();
    session.receive(R"({"seq": 9, "type": "request", "command": "runInTerminal"})");
    auto answer = session.nextSent();
    CHECK_EQUAL(answer["type"], "response");
    CHECK_EQUAL(answer["request_seq"], 9);
    CHECK_EQUAL(answer["success"], false);
    CHECK_EQUAL(answer["message"], "Not supported: runInTerminal");
}

TEST(requestsOfTheAdapterCanBeAnsweredLater) {
    auto session = Session();
    auto saved = dap::AdapterRequest();
    session.client.onRequest("runInTerminal", [&](const auto &request) { saved = request; });
    session.receive(R"({"seq": 9, "type": "request", "command": "runInTerminal",
        "arguments": {"cwd": "/"}})");
    CHECK(session.nextSent().is_null());
    CHECK_EQUAL(saved.arguments["cwd"], "/");

    session.client.respond(saved, {{"processId", 5}});
    auto answer = session.nextSent();
    CHECK_EQUAL(answer["request_seq"], 9);
    CHECK_EQUAL(answer["success"], true);
    CHECK_EQUAL(answer["body"]["processId"], 5);
}

TEST(textWhichIsNotAMessage) {
    auto session = Session();
    auto text = std::string();
    session.client.onText([&](const std::string &skipped) { text += skipped; });
    session.client.receive("gdb: unrecognized option\n");
    CHECK_EQUAL(text, "gdb: unrecognized option\n");
}

TEST(trace) {
    auto session = Session();
    auto log = std::string();
    session.client.onTrace([&](auto direction, std::string_view message) {
        log += direction == dap::Client::Direction::Sent ? "> " : "< ";
        log += json::parse(message)["type"].get<std::string>() + "\n";
    });
    session.client.send(dap::PauseRequest{});
    session.respond(1, "{}");
    CHECK_EQUAL(log, "> request\n< response\n");
}

TEST(rawRequests) {
    auto session = Session();
    auto body = json();
    session.client.sendRaw("modules", {{"start", 1}}, [&](const auto &result) { body = *result; });
    CHECK_EQUAL(session.nextSent()["arguments"]["start"], 1);
    session.respond(1, R"({"modules": []})");
    CHECK_EQUAL(body, json::parse(R"({"modules": []})"));
}

TEST_MAIN()
