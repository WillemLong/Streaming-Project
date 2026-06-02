#pragma once
#include <memory>
#include <string>
#include "service.h"

namespace httplib { class Server; }

namespace streamflix {

class RestAPI {
public:
    RestAPI(std::shared_ptr<StreamService> svc, int port);
    ~RestAPI();

    void run(); 
    void stop();

private:
    void registerRoutes();

    std::shared_ptr<StreamService>  svc_;
    std::unique_ptr<httplib::Server> server_;
    int port_;
};

} 