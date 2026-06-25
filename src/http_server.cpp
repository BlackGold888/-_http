#include "http_server.hpp"

#include <boost/asio/post.hpp>
#include <boost/asio/thread_pool.hpp>
#include <spdlog/spdlog.h>

#include <exception>
#include <string>
#include <utility>

namespace beast = boost::beast;
namespace http  = beast::http;
namespace net   = boost::asio;
using tcp       = net::ip::tcp;

namespace {
constexpr std::uint64_t kMaxBodyBytes = 64 * 1024;
}

HttpServer::HttpServer(AuthHandler& handler,
                       std::string address,
                       std::uint16_t port,
                       unsigned worker_threads)
    : handler_(handler),
      address_(std::move(address)),
      port_(port),
      worker_threads_(worker_threads == 0 ? 1 : worker_threads) {}

http::response<http::string_body> HttpServer::route(
    const http::request<http::string_body>& req) {
    http::response<http::string_body> res{http::status::ok, req.version()};
    res.set(http::field::server, "auth_register_service");
    res.set(http::field::content_type, "application/json");
    res.keep_alive(false);

    if (req.method() == http::verb::post && req.target() == "/auth/register") {
        HttpResult result = handler_.handle_register(req.body());
        res.result(static_cast<unsigned>(result.status_code));
        res.body() = std::move(result.json_body);
    } else if (req.method() == http::verb::get && req.target() == "/health") {
        res.result(http::status::ok);
        res.body() = R"({"status":"ok"})";
    } else {
        res.result(http::status::not_found);
        res.body() = R"({"success":false,"error":"not_found","message":"Not found"})";
    }

    res.prepare_payload();
    return res;
}

void HttpServer::handle_session(std::shared_ptr<tcp::socket> socket) {
    beast::error_code ec;
    beast::flat_buffer buffer;

    try {
        http::request_parser<http::string_body> parser;
        parser.body_limit(kMaxBodyBytes);

        http::read(*socket, buffer, parser, ec);
        if (ec == http::error::end_of_stream) {
            socket->shutdown(tcp::socket::shutdown_send, ec);
            return;
        }
        if (ec) {
            spdlog::debug("read error: {}", ec.message());
            return;
        }

        http::request<http::string_body> req = parser.release();
        spdlog::info("{} {}", std::string(req.method_string()),
                     std::string(req.target()));

        http::response<http::string_body> res = route(req);
        http::write(*socket, res, ec);
        if (ec) {
            spdlog::debug("write error: {}", ec.message());
        }
    } catch (const std::exception& e) {
        spdlog::error("session error: {}", e.what());
    }

    beast::error_code ignore;
    socket->shutdown(tcp::socket::shutdown_send, ignore);
}

void HttpServer::run() {
    net::io_context ioc{1};
    tcp::endpoint endpoint{net::ip::make_address(address_), port_};
    tcp::acceptor acceptor{ioc};

    acceptor.open(endpoint.protocol());
    acceptor.set_option(net::socket_base::reuse_address(true));
    acceptor.bind(endpoint);
    acceptor.listen(net::socket_base::max_listen_connections);

    net::thread_pool workers{worker_threads_};
    spdlog::info("HTTP server listening on {}:{} ({} worker threads)",
                 address_, port_, worker_threads_);

    for (;;) {
        auto socket = std::make_shared<tcp::socket>(ioc);
        beast::error_code ec;
        acceptor.accept(*socket, ec);
        if (ec) {
            spdlog::warn("accept error: {}", ec.message());
            continue;
        }
        net::post(workers, [this, socket]() { handle_session(socket); });
    }
}
