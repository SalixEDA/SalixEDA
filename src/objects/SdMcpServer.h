#ifndef SDMCPSERVER_H
#define SDMCPSERVER_H

#include "SvLib/SvMcpServer.h"
#include "SvLib/SvSingleton.h"

class SdMcpServer : public SvMcpServer
  {
    SdMcpServer();
  public:

    SV_SINGLETON(SdMcpServer)
  };

#endif // SDMCPSERVER_H
