
#include "SdMcpServer.h"


SdMcpServer::SdMcpServer()
  : SvMcpServer( "SalixEDA MCP server", "v1.0" )
  {

  //Append instructions
  // setInstructions("You are an assistant in SalixEDA, a schematic capture "
  //                 "and PCB design CAD software. Always respond in the user's language."
  //                 );
  setInstructions("Сервер управления многоканальным регистратором температур. "
                  "Используйте доступные инструменты для опроса датчиков.");


  //Append instruments
  addTool(
    "get_temperatures",
    "Возвращает текущие показания температуры с каналов регистратора в градусах Цельсия.",
        {
          SvMcpToolParam::Int("channel","Номер канала (например, от 1 до 8). Если не указан, вернутся данные по всем каналам.")
        },
        [](SvMcpServer* server, SvMcpToolCallId callId, const QJsonObject& arguments) {
    QString responseText;

     if (arguments.contains("channel")) {
       int ch = arguments["channel"].toInt();
       // Здесь позже подключите реальный опрос вашего устройства
       double fakeTemp = 23.5 + ch * 0.1;
       responseText = QString("Канал %1: %2 °C").arg(ch).arg(fakeTemp);
       }
     else {
       responseText = "Канал 1: 23.6 °C\nКанал 2: 24.1 °C\nКанал 3: 22.9 °C";
       }

     server->reply( callId, responseText );
     }
   );


  }
