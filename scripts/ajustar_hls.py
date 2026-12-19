from pathlib import Path

Import("env")

# A Cultura FM pode oferecer apenas 7 s de segmentos por playlist.
fonte = Path(env.subst("$PROJECT_LIBDEPS_DIR/$PIOENV")) / "ESP32-audioI2S/src/Audio.cpp"
original = b"if (m_f_stream) m_lVar.no_host_timer = millis() + 10000;"
ajustado = original.replace(b"10000", b"2000")
conteudo = fonte.read_bytes()
if conteudo.count(original) + conteudo.count(ajustado) != 1:
    raise RuntimeError("Verifique o temporizador HLS da ESP32-audioI2S antes de aplicar o ajuste.")
if original in conteudo:
    fonte.write_bytes(conteudo.replace(original, ajustado))
