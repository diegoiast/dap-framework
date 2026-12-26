#pragma once

#include <exception>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#include "dap/message_reader.h"
#include "dap/types.h"

namespace dap {

struct Error {
    enum class Kind {
        Rejected,        ///< The adapter answered with an error.
        InvalidResponse, ///< The adapter answered, but the response cannot be understood.
        Closed,          ///< The session ended before there was a response.
    };

    Kind kind = Kind::Rejected;
    /// Text for the user. Never empty.
    std::string message;
};

/// The response to a request, or an error.
template <typename T> class Result {
  public:
    Result(T value) : content(std::move(value)) {}
    Result(Error error) : content(std::move(error)) {}

    explicit operator bool() const { return std::holds_alternative<T>(content); }
    const T &operator*() const { return std::get<T>(content); }
    const T *operator->() const { return &std::get<T>(content); }
    const Error &error() const { return std::get<Error>(content); }

  private:
    std::variant<T, Error> content;
};

/// A request which the adapter sent to us.
struct AdapterRequest {
    Integer seq = 0;
    std::string command;
    json arguments;
};

/**
 * The client side of a debugging session.
 *
 * It does no I/O and has no threads. Give it what the adapter writes using receive(), and it
 * gives you what to write to the adapter. All the handlers are called from receive(), close(),
 * or from send() after the session was closed, in the thread which called them.
 *
 * Handlers may call any method, but must not delete the client.
 */
class Client {
  public:
    template <typename T> using ResponseHandler = std::function<void(const Result<T> &)>;

    enum class Direction { Sent, Received };

    /// @param write gets bytes, which should be written to the adapter
    explicit Client(std::function<void(std::string_view)> write);

    Client(const Client &) = delete;
    Client &operator=(const Client &) = delete;

    /// Call this when the adapter has output.
    void receive(std::string_view bytes);

    /// Call this when the adapter exits. Requests which wait for a response get an error, and
    /// so does any request which is sent later. Anything received later is ignored.
    void close();

    bool isClosed() const { return closed; }

    /// Sends a request. The handler is called exactly once.
    template <typename Request>
    void send(const Request &request,
              std::type_identity_t<ResponseHandler<typename Request::Response>> handler = {}) {
        using Response = typename Request::Response;
        auto parse = [handler = std::move(handler)](const Result<json> &body) {
            if (handler) {
                handler(parseResponse<Response>(body));
            }
        };
        sendRaw(Request::command, json(request), std::move(parse));
    }

    /// Sends a request which has no type in this library.
    void sendRaw(std::string_view command, json arguments, ResponseHandler<json> handler = {});

    /// Sets the handler of an event, for example `client.on<StoppedEvent>(...)`. An event has one
    /// handler, setting it again replaces it.
    template <typename Event> void on(std::type_identity_t<std::function<void(const Event &)>> f) {
        eventHandlers[std::string(Event::event)] = [f = std::move(f)](const json &body) {
            auto event = parse<Event>(body);
            return [f, event = std::move(event)] { f(event); };
        };
    }

    /// Called for events without a handler: gets the name and the body.
    void onOtherEvent(std::function<void(const std::string &, const json &)> handler);

    /// Handles a request which the adapter sends to us, such as "runInTerminal". The handler must
    /// call respond() or reject(), now or later. Requests without a handler are rejected.
    void onRequest(const std::string &command, std::function<void(const AdapterRequest &)> handler);
    void respond(const AdapterRequest &request, json body = json::object());
    void reject(const AdapterRequest &request, const std::string &message);

    /// Called for output which is not a message. This may explain why an adapter does not start.
    void onText(std::function<void(const std::string &)> handler);

    /// Called when a message is ignored because it is broken. The session continues.
    void onProtocolError(std::function<void(const std::string &)> handler);

    /// Called with each message in both directions, for a log.
    void onTrace(std::function<void(Direction, std::string_view)> handler);

  private:
    using EventCall = std::function<void()>;

    template <typename T> static T parse(const json &body) { return body.get<T>(); }

    template <typename T> static Result<T> parseResponse(const Result<json> &body) {
        if (!body) {
            return body.error();
        }
        try {
            return parse<T>(*body);
        } catch (const std::exception &e) {
            return Error{Error::Kind::InvalidResponse, e.what()};
        }
    }

    void write(json message);
    void handleMessage(const std::string &text);
    void handleResponse(const json &message);
    void handleEvent(const json &message);
    void handleRequest(const json &message);
    void reportText();
    void reportError(const std::string &message);

    std::function<void(std::string_view)> writeBytes;
    MessageReader reader;
    Integer nextSeq = 1;
    bool closed = false;
    std::map<Integer, ResponseHandler<json>> waiting;

    // These parse the event, and return a function which calls the handler of the user. This way
    // exceptions of the parser are not mixed with exceptions of the user.
    std::map<std::string, std::function<EventCall(const json &)>> eventHandlers;
    std::map<std::string, std::function<void(const AdapterRequest &)>> requestHandlers;
    std::function<void(const std::string &, const json &)> otherEventHandler;
    std::function<void(const std::string &)> textHandler;
    std::function<void(const std::string &)> errorHandler;
    std::function<void(Direction, std::string_view)> traceHandler;
};

} // namespace dap
