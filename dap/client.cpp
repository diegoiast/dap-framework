#include "dap/client.h"

#include "dap/utf8.h"

namespace dap {

namespace {

const auto closedError = Error{Error::Kind::Closed, "The debugging session is closed"};

// Handlers are copied before calling them, as they may replace themselves
template <typename... Parameters, typename... Arguments>
void call(std::function<void(Parameters...)> handler, Arguments &&...arguments) {
    if (handler) {
        handler(std::forward<Arguments>(arguments)...);
    }
}

std::string stringField(const json &j, const char *name) {
    auto it = j.find(name);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

std::optional<Integer> integerField(const json &j, const char *name) {
    auto it = j.find(name);
    if (it == j.end() || !it->is_number_integer()) {
        return {};
    }
    return it->get<Integer>();
}

// Optional in the protocol: a missing one is an empty object
json objectField(const json &j, const char *name) {
    auto it = j.find(name);
    return it != j.end() && !it->is_null() ? *it : json::object();
}

// The format has names of variables: "Cannot open {path}"
std::string formatMessage(const json &error) {
    auto format = stringField(error, "format");
    auto variables = objectField(error, "variables");
    auto result = std::string();
    auto position = std::size_t(0);
    while (position < format.size()) {
        auto start = format.find('{', position);
        auto end = start == std::string::npos ? start : format.find('}', start);
        if (end == std::string::npos) {
            break;
        }
        result += format.substr(position, start - position);
        auto name = format.substr(start + 1, end - start - 1);
        auto isKnown = variables.is_object() && variables.contains(name);
        auto value = isKnown ? stringField(variables, name.c_str()) : "{" + name + "}";
        result += value;
        position = end + 1;
    }
    return result + format.substr(position);
}

std::string errorMessage(const json &response) {
    auto body = objectField(response, "body");
    if (body.is_object() && body.contains("error") && body["error"].is_object()) {
        auto details = formatMessage(body["error"]);
        if (!details.empty()) {
            return details;
        }
    }
    auto message = stringField(response, "message");
    if (!message.empty()) {
        return message;
    }
    return "The request failed: " + stringField(response, "command");
}

} // namespace

Client::Client(std::function<void(std::string_view)> write) : writeBytes(std::move(write)) {}

void Client::receive(std::string_view bytes) {
    if (closed) {
        return;
    }
    reader.append(bytes);
    while (!closed) {
        auto message = reader.next();
        reportText();
        if (!message) {
            return;
        }
        // The text handler may have closed the session
        if (!closed) {
            handleMessage(*message);
        }
    }
}

void Client::close() {
    if (closed) {
        return;
    }
    closed = true;
    auto unanswered = std::exchange(waiting, {});
    for (const auto &[seq, handler] : unanswered) {
        call(handler, Result<json>(closedError));
    }
}

void Client::sendRaw(std::string_view command, json arguments, ResponseHandler<json> handler) {
    if (closed) {
        call(handler, Result<json>(closedError));
        return;
    }
    auto seq = nextSeq++;
    waiting[seq] = std::move(handler);
    write({{"seq", seq},
           {"type", "request"},
           {"command", command},
           {"arguments", std::move(arguments)}});
}

void Client::onOtherEvent(std::function<void(const std::string &, const json &)> handler) {
    otherEventHandler = std::move(handler);
}

void Client::onRequest(const std::string &command,
                       std::function<void(const AdapterRequest &)> handler) {
    requestHandlers[command] = std::move(handler);
}

void Client::respond(const AdapterRequest &request, json body) {
    if (closed) {
        return;
    }
    write({{"seq", nextSeq++},
           {"type", "response"},
           {"request_seq", request.seq},
           {"success", true},
           {"command", request.command},
           {"body", std::move(body)}});
}

void Client::reject(const AdapterRequest &request, const std::string &message) {
    if (closed) {
        return;
    }
    write({{"seq", nextSeq++},
           {"type", "response"},
           {"request_seq", request.seq},
           {"success", false},
           {"command", request.command},
           {"message", message}});
}

void Client::onText(std::function<void(const std::string &)> handler) {
    textHandler = std::move(handler);
}

void Client::onProtocolError(std::function<void(const std::string &)> handler) {
    errorHandler = std::move(handler);
}

void Client::onTrace(std::function<void(Direction, std::string_view)> handler) {
    traceHandler = std::move(handler);
}

void Client::write(json message) {
    // Without "replace" this throws if a string is not valid UTF-8, such as a path in Latin-1
    auto text = message.dump(-1, ' ', false, json::error_handler_t::replace);
    call(traceHandler, Direction::Sent, std::string_view(text));
    writeBytes("Content-Length: " + std::to_string(text.size()) + "\r\n\r\n" + text);
}

void Client::handleMessage(const std::string &text) {
    call(traceHandler, Direction::Received, std::string_view(text));
    auto message = json::parse(text, nullptr, false);
    if (message.is_discarded()) {
        message = json::parse(toValidUtf8(text), nullptr, false);
    }
    if (!message.is_object()) {
        reportError("Not a JSON object: " + text.substr(0, 200));
        return;
    }

    auto type = stringField(message, "type");
    if (type == "response") {
        handleResponse(message);
    } else if (type == "event") {
        handleEvent(message);
    } else if (type == "request") {
        handleRequest(message);
    } else {
        reportError("Unknown type of message: " + text.substr(0, 200));
    }
}

void Client::handleResponse(const json &message) {
    auto seq = integerField(message, "request_seq");
    auto request = seq ? waiting.extract(*seq) : decltype(waiting)::node_type();
    if (!request) {
        reportError("Response to an unknown request: " + stringField(message, "command"));
        return;
    }

    auto success = message.find("success");
    if (success == message.end() || !success->is_boolean()) {
        auto error = Error{Error::Kind::InvalidResponse, "missing field: success"};
        call(request.mapped(), Result<json>(error));
    } else if (!success->get<bool>()) {
        auto error = Error{Error::Kind::Rejected, errorMessage(message)};
        call(request.mapped(), Result<json>(error));
    } else {
        call(request.mapped(), Result<json>(objectField(message, "body")));
    }
}

void Client::handleEvent(const json &message) {
    auto name = stringField(message, "event");
    auto body = objectField(message, "body");
    auto it = eventHandlers.find(name);
    if (it == eventHandlers.end()) {
        call(otherEventHandler, name, body);
        return;
    }

    auto callHandler = EventCall();
    try {
        callHandler = it->second(body);
    } catch (const std::exception &e) {
        reportError("Broken event " + name + ": " + e.what());
        return;
    }
    callHandler();
}

void Client::handleRequest(const json &message) {
    auto request =
        AdapterRequest{integerField(message, "seq").value_or(0), stringField(message, "command"),
                       objectField(message, "arguments")};
    auto it = requestHandlers.find(request.command);
    if (it == requestHandlers.end()) {
        reject(request, "Not supported: " + request.command);
        return;
    }
    call(it->second, request);
}

void Client::reportText() {
    auto text = reader.takeSkippedText();
    if (!text.empty()) {
        call(textHandler, text);
    }
}

void Client::reportError(const std::string &message) { call(errorHandler, message); }

} // namespace dap
