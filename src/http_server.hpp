#pragma once

#include <boost/asio/ip/tcp.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>

#include <cstdint>
#include <memory>
#include <string>

#include "auth_handler.hpp"

class HttpServer {
public:
    HttpServer(AuthHandler& handler,
               std::string address,
               std::uint16_t port,
               unsigned worker_threads);

    void run();

private:
    using tcp = boost::asio::ip::tcp;

    void handle_session(std::shared_ptr<tcp::socket> socket);
    boost::beast::http::response<boost::beast::http::string_body> route(
        const boost::beast::http::request<boost::beast::http::string_body>& req);

    AuthHandler&  handler_;
    std::string   address_;
    std::uint16_t port_;
    unsigned      worker_threads_;
};
