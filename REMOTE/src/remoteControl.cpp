// // api_server.cpp (Async HTTP server with clear error messages)
// #include <boost/beast/core.hpp>
// #include <boost/beast/http.hpp>
// #include <boost/asio.hpp>
// #include <iostream>
// #include <iomanip>
// #include <fstream>
// #include <thread>
// #include <chrono>
// #include <atomic>
// #include "REMOTE_API.h"

// #define RESP_SUCCESS   "SUCCESS"
// #define RESP_UNAUTH    "UNAUTHORIZED"
// #define RESP_FORBID    "FORBIDDEN"
// #define RESP_BAD       "BAD_REQUEST"
// #define RESP_NOTFOUND  "NOT_FOUND"
// #define RESP_FAILURE   "FAILURE"

// using tcp = boost::asio::ip::tcp;
// namespace http = boost::beast::http;
// using sysClk = std::chrono::system_clock;

// // Global Variables
// static bool   claimed       = false;
// static std::string claimedIp;

// static const std::string accessPassword = "strongpass";
// static std::ofstream    logFile;

// // Asio resources
// static std::unique_ptr<boost::asio::io_context> iocPtr;
// static std::unique_ptr<tcp::acceptor>             acceptorPtr;
// static std::thread                                serverThread;
// static std::atomic<bool>                          serverRunning{false};

// // Callbacks for range, mode, and video
// static REMOTE_SwitchCallback  remoteCallback = nullptr;

// static std::string timeStamp()
// {
//     time_t t = sysClk::to_time_t(sysClk::now());
//     char buf[32];
//     std::strftime(buf, sizeof(buf), "%Y-%m-%d_%H:%M:%S", std::localtime(&t));
//     return buf;
// }

// // Log helper
// void logRequest(const std::string& clientIp,
//                 const std::string& method,
//                 const std::string& target,
//                 const std::string& result)
// {
//     if (!logFile.is_open()) return;
//     logFile << "[" << timeStamp() << "] "
//             << clientIp << " "
//             << method   << " "
//             << std::left << std::setw(20) << target << " "
//             << "Status:" << result << std::endl;
//     logFile.flush();
// }

// bool isAuthorized(const http::request<http::string_body>& req)
// {
//     auto it = req.find("Password");
//     return (it != req.end() && it->value() == accessPassword);
// }

// void handleSession(std::shared_ptr<tcp::socket> socket)
// {
//     constexpr std::size_t MAX_BODY = 8192;
//     boost::beast::flat_buffer buffer;
//     http::request<http::string_body> req;
//     boost::system::error_code ec;

//     // Read request
//     http::read(*socket, buffer, req, ec);
//     if (ec) return;

//     // Reject oversized bodies
//     if (req.body().size() > MAX_BODY)
//     {
//         http::response<http::string_body> res{http::status::bad_request,
//                                               req.version()};
//         res.set(http::field::content_type, "text/plain");
//         res.body() = RESP_BAD;
//         res.prepare_payload();
//         http::write(*socket, res, ec);
//         return;
//     }

//     // Identify client
//     std::string clientIp = socket->remote_endpoint(ec)
//                                .address().to_string();
//     std::string method   = req.method_string().to_string();
//     std::string target   = req.target().to_string();

//     // Prepare response
//     http::response<http::string_body> res{http::status::ok,
//                                           req.version()};
//     res.set(http::field::content_type, "text/plain");

//     // Authentication
//     if (!isAuthorized(req))
//     {
//         res.result(http::status::unauthorized);
//         res.body() = RESP_UNAUTH;
//         res.prepare_payload();
//         http::write(*socket, res, ec);
//         logRequest(clientIp, method, target, res.body());
//         return;
//     }

//     // Claim
//     if (target == "/claim")
//     {
//         if (!claimed)
//         {
//             claimed   = true;
//             claimedIp = clientIp;
//             res.body() = RESP_SUCCESS;
//         }
//         else
//         {
//             res.result(http::status::forbidden);
//             res.body() = RESP_FORBID;
//         }
//     }
//     // Release
//     else if (target == "/release")
//     {
//         if (claimed && claimedIp == clientIp)
//         {
//             claimed = false;
//             claimedIp.clear();
//             res.body() = RESP_SUCCESS;
//         }
//         else
//         {
//             res.result(http::status::forbidden);
//             res.body() = RESP_FORBID;
//         }
//     }
//     // Access control
//     else if (!claimed || claimedIp != clientIp)
//     {
//         res.result(http::status::forbidden);
//         res.body() = RESP_FORBID;
//     }
// 	else if (target == "/view" && req.method() == http::verb::post)
//     {
//         if (remoteCallback)
//         {
//             try {
//                 // body must be a decimal int (0..4)
//                 remoteCallback(eREMOTE_VIEW, std::stoi(req.body()));
//                 res.body() = RESP_SUCCESS;
//             }
//             catch (...) {
//                 res.result(http::status::bad_request);
//                 res.body() = RESP_BAD;
//             }
//         }
//         else
//         {
//             res.result(http::status::failed_dependency);
//             res.body() = RESP_FAILURE;
//         }
//     }
//     /*// Range
//     else if (target == "/range" && req.method() == http::verb::post)
//     {
//         if (remoteCallback)
//         {
//             try 
//             { 
//                 remoteCallback(eREMOTE_RANGE, std::stoi(req.body())); 
//                 res.body() = RESP_SUCCESS;
//             }
//             catch(...) 
//             { 
//                 res.result(http::status::bad_request); 
//                 res.body() = RESP_BAD; 
//             }
//         }
//         else
//         {
//             res.result(http::status::failed_dependency);
//             res.body() = RESP_FAILURE;
//         }
//     }*/
//     /*// Mode
//     else if (target == "/mode" && req.method() == http::verb::post)
//     {
//         if (remoteCallback)
//         {
//             try 
//             { 
//                 remoteCallback(eREMOTE_MODE, std::stoi(req.body())); 
//                 res.body() = RESP_SUCCESS;
//             }
//             catch(...) 
//             { 
//                 res.result(http::status::bad_request); 
//                 res.body() = RESP_BAD; 
//             }
//         }
//         else
//         {
//             res.result(http::status::failed_dependency);
//             res.body() = RESP_FAILURE;
//         }
//     }*/
//     // VideoStream
//     else if (target == "/videostream" && req.method() == http::verb::post)
//     {
//         if (remoteCallback)
//         {
//             try 
//             { 
//                 remoteCallback(eREMOTE_VIDEO, std::stoi(req.body())); 
//                 res.body() = RESP_SUCCESS;
//             }
//             catch(...) 
//             { 
//                 res.result(http::status::bad_request); 
//                 res.body() = RESP_BAD; 
//             }
//         }
//         else
//         {
//             res.result(http::status::failed_dependency);
//             res.body() = RESP_FAILURE;
//         }
//     }
//     // Not found
//     else
//     {
//         res.result(http::status::not_found);
//         res.body() = RESP_NOTFOUND;
//     }

//     // Send response
//     res.prepare_payload();
//     http::write(*socket, res, ec);
//     if (ec)
//     {
//         logFile << "[Error] write failed: " << ec.message() << std::endl;
//     }
//     // Log request outcome
//     logRequest(clientIp, method, target, res.body());
// }

// void doAccept()
// {
//     if (!serverRunning) return;
//     auto socket = std::make_shared<tcp::socket>(*iocPtr);
//     acceptorPtr->async_accept(*socket, [socket](boost::system::error_code ec)
//     {
//         if (!ec) handleSession(socket);
//         doAccept();
//     });
// }

// extern "C" void REMOTE_Start(unsigned short port, int coreId)
// {
//     if (serverRunning) return;

//     logFile.open("api_server.log");
//     if(logFile.is_open())
//     {
//         logFile << "[" << timeStamp() << "] [server] STARTED\n";
//         logFile.flush();
//     }

//     iocPtr      = std::make_unique<boost::asio::io_context>();
//     acceptorPtr = std::make_unique<tcp::acceptor>(*iocPtr,
//                        tcp::endpoint(tcp::v4(), port));
//     serverRunning = true;

//     serverThread = std::thread([coreId]() {
//         if (coreId >= 0)
//         {
//             cpu_set_t cs;
//             CPU_ZERO(&cs);
//             CPU_SET(coreId, &cs);
//             pthread_setaffinity_np(pthread_self(), sizeof(cs), &cs);
//         }
//         doAccept();
//         iocPtr->run();
//     });
// }

// extern "C" void REMOTE_Stop()
// {
//     if (!serverRunning) return;
//     serverRunning = false;
//     logFile << "[" << timeStamp() << "] [server] STOPPED\n\n\n";
//     logFile.flush();

//     acceptorPtr->close();
//     iocPtr->stop();
//     if (serverThread.joinable()) serverThread.join();
//     logFile.close();
//     acceptorPtr.reset(); 
//     iocPtr.reset();
// }

// extern "C" void REMOTE_RegisterCallback(REMOTE_SwitchCallback cb) { remoteCallback = cb; }
