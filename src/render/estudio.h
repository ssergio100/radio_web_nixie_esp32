#pragma once
#include "src/render/display_radio.h"

class WebServer;

#if RADIO_UI_TFT_POC
void iniciarEstudio(WebServer& servidor);
bool estudioAtivo();
void aplicarCoresAuxiliaresEstudio(AparenciaRelogio& aparencia);
bool estudioUsaMedidor(bool radio);
bool estudioUsaCpu(bool radio);
bool estudioUsaPonteiroVu(bool radio);
bool estudioUsaPulso(bool radio);
bool capturarEstadoEstudio(EstadoUiTftPoc& estado);
void atualizarDisplayEstudio();
using EnviarAreaEstudio = void (*)(int x, int y, int largura, int altura, uint16_t* pixels);
bool desenharEstudio(const EstadoUiTftPoc& estado, bool inteira, EnviarAreaEstudio enviar, bool& animada);
bool animarEstudio(bool radio, EnviarAreaEstudio enviar);
#endif
