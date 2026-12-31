'use strict';

/* início comum.js */
const porId = id => document.getElementById(id);
/* fim comum.js */

function escaparHtml(texto) {
    const elemento = document.createElement("div");
    elemento.textContent = texto;

    return elemento.innerHTML.replaceAll('"', '&quot;');
}

async function requisitar(url, opcoes) {
    const resposta = await fetch(url, opcoes);
    const dados = await resposta.json().catch(function () { return {}; });

    if (!resposta.ok) {
        throw new Error(dados.erro || "Falha na comunicação com o rádio");
    }

    return dados;
}

const secoes = {
    '/': { id: 'radios', iniciar: iniciarRadios },
    '/alarmes': { id: 'alarmes', iniciar: iniciarAlarmes },
    '/upload': { id: 'arquivos', iniciar: iniciarArquivos }
};

function abrirSecao() {
    const atual = secoes[location.pathname] || secoes['/'];
    for (const [caminho, secao] of Object.entries(secoes)) {
        const painel = porId(secao.id);
        if (!painel.hidden && secao !== atual) secao.sair?.();
        painel.hidden = secao !== atual;
        const link = document.querySelector('nav a[href="' + caminho + '"]');
        if (secao === atual) link.setAttribute('aria-current', 'page');
        else link.removeAttribute('aria-current');
    }
    if (!atual.carregar) atual.carregar = atual.iniciar();
    atual.carregar();
}

document.querySelector('nav').addEventListener('click', evento => {
    const link = evento.target.closest('a');
    if (!link || !secoes[link.pathname] || evento.ctrlKey || evento.metaKey || evento.shiftKey || evento.altKey) return;
    evento.preventDefault();
    if (location.pathname === link.pathname) return;
    history.pushState(null, '', link.pathname);
    abrirSecao();
});
window.addEventListener('popstate', abrirSecao);
abrirSecao();

function iniciarRadios() {
  const corpoTabela = porId('corpoTabela');
  const listaVazia = porId('listaVazia');
  const quantidadeRadios = porId('quantidadeRadios');
  const modalRadio = porId('modalRadio');
  const formRadio = porId('formRadio');
  const campoNome = porId('nome');
  const campoUrl = porId('url');
  const modalPesquisa = porId('modalPesquisa');
  const formPesquisa = porId('formPesquisa');
  const termoPesquisa = porId('termoPesquisa');
  const paisPesquisa = porId('paisPesquisa');
  const regiaoPesquisa = porId('regiaoPesquisa');
  const codecPesquisa = porId('codecPesquisa');
  const minimo = porId('bitrateMin');
  const maximo = porId('bitrateMax');
  const estadoPesquisa = porId('estadoPesquisa');
  const paises = new Map();
  const regioes = new Map();
  let editando = null;
  let consultaAtual;
  let carregandoPaises = false;
  const generoPesquisa = porId('generoPesquisa');
  const resultadosPesquisa = porId('resultadosPesquisa');
  const areaPreview = porId('areaPreview');
  const nomePreview = porId('nomePreview');
  const statusPreview = porId('statusPreview');
  const playerPreview = porId('playerPreview');
  const botoesEstrelas = document.querySelectorAll(
    "#seletorEstrelas button"
  );
  let estrelasSelecionadas = 3;
  let radios = [];
  let radiosEncontradas = [];
  let indicePreview = -1;
  let adicionandoResultadoPesquisa = false;
  function criarTextoEstrelas(quantidade) {
    let html = "";
    for (let i = 1; i <= 5; i++) {
      if (i <= quantidade) {
        html += "<span>★</span>";
      } else {
        html += '<span class="estrela-vazia">★</span>';
      }
    }
    return html;
  }
  function acoesRadio(radio) {
    const id = Number(radio.id);
    return `<button type="button" class="btn-editar" data-id="${id}">Editar</button>
      <button type="button" class="btn-excluir" data-id="${id}">Excluir</button>`;
  }
  function renderizarRadios() {
    listaVazia.style.display = radios.length ? "none" : "block";
    quantidadeRadios.textContent = radios.length === 1 ? "1 rádio cadastrada" :
      radios.length ? radios.length + " rádios cadastradas" : "Nenhuma rádio cadastrada";
    corpoTabela.innerHTML = radios.map(radio => `
      <tr>
        <td><span class="radio-nome">${escaparHtml(radio.nome)}</span>
          <span class="radio-url" title="${escaparHtml(radio.url)}">${escaparHtml(radio.url)}</span></td>
        <td><span class="estrelas-tabela" aria-label="${Number(radio.estrelas)} de 5 estrelas">${criarTextoEstrelas(radio.estrelas)}</span></td>
        <td><div class="acoes-radio">${acoesRadio(radio)}</div></td>
      </tr>`).join("");
    if (radiosEncontradas.length) renderizarResultadosPesquisa();
  }
  async function carregarRadios() {
    quantidadeRadios.textContent = "Carregando rádios...";
    try {
      radios = await requisitar("/api/radios");
      if (!Array.isArray(radios)) {
        radios = [];
      }
      renderizarRadios();
    } catch (erro) {
      radios = [];
      renderizarRadios();
      quantidadeRadios.textContent =
        "Não foi possível carregar as rádios";
      alert(erro.message);
    }
  }
  function abrirModal(nome, url, origemPesquisa, radio = null) {
    formRadio.reset();
    editando = radio;
    porId('tituloRadio').textContent = radio ? 'Editar rádio' : 'Nova rádio';
    formRadio.querySelector('[data-fechar-modal="false"]').hidden = Boolean(radio);
    formRadio.querySelector('[data-fechar-modal="true"]').textContent = radio ? 'Salvar alterações' : 'Adicionar e fechar';
    estrelasSelecionadas = radio?.estrelas || 3;
    atualizarSeletorEstrelas();
    adicionandoResultadoPesquisa = Boolean(origemPesquisa);
    campoNome.value = nome || "";
    campoUrl.value = url || "";
    modalRadio.classList.add("aberto");
    campoNome.focus();
  }
  function fecharModal() {
    modalRadio.classList.remove("aberto");
    adicionandoResultadoPesquisa = false;
  }
  function atualizarSeletorEstrelas() {
    botoesEstrelas.forEach(function (botao) {
      const valor = Number(botao.dataset.valor);
      botao.classList.toggle(
        "ativa",
        valor <= estrelasSelecionadas
      );
    });
  }
  function abrirPesquisa() {
    modalPesquisa.classList.add("aberto");
    termoPesquisa.focus();
    if (!paises.size && !carregandoPaises) carregarPaises();
  }
  function pararPreview() {
    playerPreview.pause();
    playerPreview.removeAttribute("src");
    playerPreview.load();
    areaPreview.classList.remove("ativo");
    indicePreview = -1;
    resultadosPesquisa
      .querySelectorAll(".btn-testar")
      .forEach(function (botao) {
        botao.classList.remove("tocando");
        botao.textContent = "Testar";
      });
  }
  function fecharPesquisa() {
    consultaAtual?.abort();
    pararPreview();
    modalPesquisa.classList.remove("aberto");
  }
  function obterUrlRadio(radio) {
    return [radio.url_resolved, radio.url].find(url => typeof url === 'string' && /^https?:\/\//i.test(url)) || '';
  }
  function criarDetalhesRadio(radio) {
    const pais = paises.get(radio.countrycode)?.rotulo || radio.country;
    return [radio.state, pais, radio.codec, Number(radio.bitrate) > 0 && radio.bitrate + " kbps"]
      .filter(Boolean).join(" · ");
  }
  function renderizarResultadosPesquisa() {
    if (radiosEncontradas.length === 0) {
      resultadosPesquisa.innerHTML = `
        <div class="mensagem-pesquisa">
          Nenhuma rádio encontrada.
        </div>
      `;
      return;
    }
    resultadosPesquisa.innerHTML =
      radiosEncontradas.map(function (radio, indice) {
        const url = obterUrlRadio(radio);
        const cadastrada = radios.find(item => item.url === url || item.url === radio.url);
        return `
          <div class="resultado-radio">
            <div class="resultado-informacao">
              <strong class="resultado-nome">
                ${escaparHtml(radio.name || "Sem nome")}
              </strong>
              <span class="resultado-detalhes">
                ${escaparHtml(criarDetalhesRadio(radio))}
              </span>
              <span
                class="resultado-url"
                title="${escaparHtml(url)}"
              >
                ${escaparHtml(url)}
              </span>
            </div>
            <div class="resultado-acoes">
              <button
                type="button"
                class="btn-testar"
                data-indice="${indice}"
              >
                Testar
              </button>
              ${cadastrada ? acoesRadio(cadastrada) :
                `<button type="button" class="btn-importar" data-indice="${indice}">Adicionar</button>`}
            </div>
          </div>
        `;
      }).join("");
  }
  async function consultarDiretorio(caminho, sinal) {
    for (const host of ['de1', 'at1', 'nl1']) {
      const controle = new AbortController();
      const cancelar = () => controle.abort();
      const prazo = setTimeout(cancelar, 8000);
      sinal?.addEventListener('abort', cancelar);
      try {
        const resposta = await fetch('https://' + host + '.api.radio-browser.info/json/' + caminho,
          { signal: controle.signal });
        if (resposta.ok) {
          const dados = await resposta.json();
          if (Array.isArray(dados)) return dados;
        }
      } catch (erro) {
        if (sinal?.aborted) throw erro;
      } finally {
        clearTimeout(prazo);
        sinal?.removeEventListener('abort', cancelar);
      }
    }
    throw new Error('Radio Browser indisponível. Tente novamente.');
  }
  async function carregarPaises() {
    carregandoPaises = true;
    try {
      const lista = await consultarDiretorio('countries?hidebroken=true');
      const nomes = typeof Intl.DisplayNames === 'function'
        ? new Intl.DisplayNames(['pt-BR'], {type:'region'}) : null;
      for (const {iso_3166_1: codigo, name} of lista) {
        if (/^[A-Z]{2}$/.test(codigo) && name) paises.set(codigo, {name, rotulo: nomes?.of(codigo) || name});
      }
      if (!paises.size) throw new Error('Catálogo de países vazio.');
      const atual = paisPesquisa.value;
      const opcoes = [...paises].sort((a,b) => a[1].rotulo.localeCompare(b[1].rotulo, 'pt-BR'));
      paisPesquisa.replaceChildren(new Option('Todos os países', ''),
        ...opcoes.map(([codigo, pais]) => new Option(pais.rotulo, codigo, codigo === 'BR')));
      paisPesquisa.value = paises.has(atual) ? atual : '';
      carregarRegioes();
    } catch (erro) {
      estadoPesquisa.textContent = 'Lista reduzida de países. Digite a região desejada.';
    } finally {
      carregandoPaises = false;
    }
  }
  async function carregarRegioes() {
    const codigo = paisPesquisa.value;
    const pais = paises.get(codigo);
    const lista = porId('regioes');
    lista.replaceChildren();
    if (!pais) return;
    try {
      if (!regioes.has(codigo)) {
        const dados = await consultarDiretorio('states/' + encodeURIComponent(pais.name) + '/?hidebroken=true');
        const nomes = dados.filter(r => r.name && (!r.countrycode || r.countrycode === codigo)).map(r => r.name);
        regioes.set(codigo, [...new Set(nomes)].sort((a,b) => a.localeCompare(b, 'pt-BR')));
      }
      if (codigo === paisPesquisa.value) lista.replaceChildren(...regioes.get(codigo).map(nome => new Option(nome, nome)));
    } catch (erro) {
      if (codigo === paisPesquisa.value) estadoPesquisa.textContent = 'Regiões indisponíveis. Digite a região desejada.';
    }
  }
  paisPesquisa.onchange = () => {
    regiaoPesquisa.value = '';
    carregarRegioes();
  };
  formPesquisa.onreset = () => {
    consultaAtual?.abort();
    pararPreview();
    radiosEncontradas = [];
    resultadosPesquisa.textContent = '';
    maximo.setCustomValidity('');
    estadoPesquisa.textContent = 'Filtros limpos. Brasil selecionado por padrão.';
    queueMicrotask(carregarRegioes);
  };
  minimo.oninput = maximo.oninput = () => maximo.setCustomValidity('');
  async function pesquisarRadios() {
    if (minimo.value && maximo.value && +minimo.value > +maximo.value) {
      maximo.setCustomValidity('O máximo deve ser igual ou superior ao mínimo.');
      maximo.reportValidity();
      return;
    }
    pararPreview();
    radiosEncontradas = [];
    resultadosPesquisa.replaceChildren();
    estadoPesquisa.textContent = 'Consultando o Radio Browser…';
    const parametros = new URLSearchParams({hidebroken:'true', order:'votes', reverse:'true', limit:'50'});
    const regiao = regiaoPesquisa.value.trim();
    for (const [chave, valor] of Object.entries({
      name: termoPesquisa.value.trim(), countrycode: paisPesquisa.value, state: regiao,
      tag: generoPesquisa.value, codec: codecPesquisa.value, bitrateMin: minimo.value, bitrateMax: maximo.value
    })) {
      if (valor) parametros.set(chave, valor);
    }
    if (regioes.get(paisPesquisa.value)?.includes(regiao)) parametros.set('stateExact','true');
    consultaAtual = new AbortController();
    const sinal = consultaAtual.signal;
    try {
      const dados = await consultarDiretorio('stations/search?' + parametros, sinal);
      if (sinal.aborted) return;
      radiosEncontradas = dados.filter(radio => radio && obterUrlRadio(radio));
      const total = radiosEncontradas.length;
      estadoPesquisa.textContent = (total === 1 ? '1 resultado' : total + ' resultados') + ' · Até 50 por busca, por número de votos';
      renderizarResultadosPesquisa();
      resultadosPesquisa.scrollTop = 0;
    } catch (erro) {
      if (!sinal.aborted) estadoPesquisa.textContent = erro.message;
    }
  }
  function testarRadio(indice) {
    const radio = radiosEncontradas[indice];
    if (!radio) {
      return;
    }
    if (indicePreview === indice && !playerPreview.paused) {
      playerPreview.pause();
      const botaoAtual = resultadosPesquisa.querySelector(
        '.btn-testar[data-indice="' + indice + '"]'
      );
      if (botaoAtual) {
        botaoAtual.classList.remove("tocando");
        botaoAtual.textContent = "Testar";
      }
      return;
    }
    pararPreview();
    indicePreview = indice;
    nomePreview.textContent = radio.name || "Sem nome";
    statusPreview.textContent = "Carregando transmissão...";
    areaPreview.classList.add("ativo");
    const botao = resultadosPesquisa.querySelector(
      '.btn-testar[data-indice="' + indice + '"]'
    );
    if (botao) {
      botao.classList.add("tocando");
      botao.textContent = "Parar";
    }
    playerPreview.src = obterUrlRadio(radio);
    playerPreview.play().catch(function () {
      statusPreview.textContent =
        "O navegador não conseguiu reproduzir esta transmissão.";
      if (botao) {
        botao.classList.remove("tocando");
        botao.textContent = "Testar";
      }
    });
  }
  function prepararRadioParaAdicionar(indice) {
    const radio = radiosEncontradas[indice];
    if (!radio) {
      return;
    }
    const nome = (radio.name || "").trim().slice(0, 50);
    const url = obterUrlRadio(radio);
    pararPreview();
    abrirModal(nome, url, true);
  }
  async function salvarRadio(nome, url) {
    const destino = editando ? '/api/radios?id=' + Number(editando.id) : '/api/radios';
    const resposta = await fetch(destino, {
      method: editando ? 'PUT' : 'POST',
      headers: {'Content-Type':'application/json'},
      body: JSON.stringify({nome, url, estrelas: estrelasSelecionadas})
    });
    const dados = await resposta.json().catch(() => ({}));
    if (!resposta.ok || !dados.sucesso) {
      if (editando && resposta.status === 404 && dados.erro !== 'Rádio não encontrada') {
        throw new Error('Atualize o firmware para editar emissoras.');
      }
      throw new Error(dados.erro || 'Não foi possível salvar a rádio.');
    }
  }
  async function excluirRadio(id, botao) {
    const radio = radios.find(function (item) {
      return Number(item.id) === id;
    });
    if (!radio) {
      return;
    }
    const confirmado = confirm(
      'Excluir a rádio "' + radio.nome + '"?'
    );
    if (!confirmado) {
      return;
    }
    botao.disabled = true;
    botao.setAttribute("aria-busy", "true");
    botao.textContent = "Excluindo...";
    try {
      const resposta = await fetch(
        "/api/radios?id=" + id,
        {
          method: "DELETE"
        }
      );
      if (!resposta.ok) {
        const dados = await resposta.json().catch(function () {
          return {};
        });
        throw new Error(
          dados.erro ||
          "Não foi possível excluir a rádio"
        );
      }
      await carregarRadios();
    } catch (erro) {
      alert(erro.message);
    } finally {
      if (botao.isConnected) {
        botao.disabled = false;
        botao.removeAttribute("aria-busy");
        botao.textContent = "Excluir";
      }
    }
  }
  document
    .getElementById("btnNovaRadio")
    .addEventListener("click", function () {
      abrirModal();
    });
  document
    .getElementById("btnPesquisarRadio")
    .addEventListener("click", abrirPesquisa);
  document
    .getElementById("btnFecharModal")
    .addEventListener("click", fecharModal);
  document
    .getElementById("btnCancelar")
    .addEventListener("click", fecharModal);
  document
    .getElementById("btnFecharPesquisa")
    .addEventListener("click", fecharPesquisa);
  formPesquisa.addEventListener("submit", async function (evento) {
    evento.preventDefault();
    const botaoBuscar = formPesquisa.querySelector(".btn-buscar");
    botaoBuscar.disabled = true;
    botaoBuscar.setAttribute("aria-busy", "true");
    botaoBuscar.textContent = "Pesquisando...";
    try {
      await pesquisarRadios();
    } finally {
      botaoBuscar.disabled = false;
      botaoBuscar.removeAttribute("aria-busy");
      botaoBuscar.textContent = "Buscar";
    }
  });
  resultadosPesquisa.addEventListener("click", function (evento) {
    const botaoTestar = evento.target.closest(".btn-testar");
    if (botaoTestar) {
      testarRadio(Number(botaoTestar.dataset.indice));
      return;
    }
    const botaoImportar = evento.target.closest(".btn-importar");
    if (botaoImportar) {
      prepararRadioParaAdicionar(
        Number(botaoImportar.dataset.indice)
      );
    }
  });
  playerPreview.addEventListener("playing", function () {
    statusPreview.textContent = "Reproduzindo prévia";
  });
  playerPreview.addEventListener("waiting", function () {
    statusPreview.textContent = "Carregando transmissão...";
  });
  playerPreview.addEventListener("error", function () {
    statusPreview.textContent =
      "Esta transmissão não pôde ser reproduzida no navegador.";
  });
  botoesEstrelas.forEach(function (botao) {
    botao.addEventListener("click", function () {
      estrelasSelecionadas = Number(
        botao.dataset.valor
      );
      atualizarSeletorEstrelas();
    });
  });
  formRadio.addEventListener(
    "submit",
    async function (evento) {
      evento.preventDefault();
      const nome = campoNome.value.trim();
      const url = campoUrl.value.trim();
      if (!nome || !url) {
        return;
      }
      const bytes = new TextEncoder();
      if (!/^https?:\/\//.test(url) || bytes.encode(nome).length > 63 || bytes.encode(url).length > 511) {
        alert('Use um nome de até 63 bytes e um endereço HTTP ou HTTPS de até 511 bytes.');
        return;
      }
      const botaoAcionado = evento.submitter;
      const deveFecharModal =
        editando || !botaoAcionado ||
        botaoAcionado.dataset.fecharModal === "true";
      const origemPesquisa = adicionandoResultadoPesquisa;
      const botoesAdicionar = formRadio.querySelectorAll(
        ".btn-adicionar"
      );
      const textosBotoes = Array.from(botoesAdicionar).map(
        function (botao) {
          return botao.textContent;
        }
      );
      botoesAdicionar.forEach(function (botao) {
        botao.disabled = true;
      });
      if (botaoAcionado) {
        botaoAcionado.setAttribute("aria-busy", "true");
        botaoAcionado.textContent = editando ? "Salvando..." : "Adicionando...";
      }
      try {
        await salvarRadio(nome, url);
        await carregarRadios();
        if (deveFecharModal) {
          fecharModal();
          if (origemPesquisa) {
            fecharPesquisa();
          }
        } else if (origemPesquisa) {
          fecharModal();
        } else {
          formRadio.reset();
          estrelasSelecionadas = 3;
          atualizarSeletorEstrelas();
          campoNome.focus();
        }
      } catch (erro) {
        alert(erro.message);
      } finally {
        botoesAdicionar.forEach(function (botao, indice) {
          botao.disabled = false;
          botao.removeAttribute("aria-busy");
          botao.textContent = textosBotoes[indice];
        });
      }
    }
  );
  function acionarCadastro(evento) {
    const botao = evento.target.closest('button[data-id]');
    if (!botao) return;
    const id = Number(botao.dataset.id);
    const radio = radios.find(item => Number(item.id) === id);
    if (!radio) return;
    pararPreview();
    if (botao.classList.contains('btn-editar')) abrirModal(radio.nome, radio.url, false, radio);
    else if (botao.classList.contains('btn-excluir')) excluirRadio(id, botao);
  }
  corpoTabela.addEventListener('click', acionarCadastro);
  resultadosPesquisa.addEventListener('click', acionarCadastro);
  modalRadio.addEventListener("click", function (evento) {
    if (evento.target === modalRadio) {
      fecharModal();
    }
  });
  modalPesquisa.addEventListener("click", function (evento) {
    if (evento.target === modalPesquisa) {
      fecharPesquisa();
    }
  });
  document.addEventListener("keydown", function (evento) {
    if (!porId("radios").hidden && evento.key === "Escape") {
      if (modalRadio.classList.contains("aberto")) {
        fecharModal();
      } else {
        fecharPesquisa();
      }
    }
  });
  atualizarSeletorEstrelas();
  this.sair = () => {
    fecharModal();
    fecharPesquisa();
  };
  return carregarRadios;
}

function iniciarAlarmes() {
  const DIAS = {
    dom: "Dom", seg: "Seg", ter: "Ter", qua: "Qua",
    qui: "Qui", sex: "Sex", sab: "Sáb"
  };
  const corpoTabela = porId('corpoTabelaAlarme');
  const listaVazia = porId('listaVaziaAlarme');
  const resumo = porId('resumo');
  const mensagem = porId('mensagem');
  const modal = porId('modal');
  const form = porId('formAlarme');
  const tituloModal = porId('tituloModal');
  const campoNome = porId('nomeAlarme');
  const campoHorario = porId('horario');
  const campoData = porId('campoData');
  const campoDataEntrada = porId('data');
  const campoDias = porId('campoDias');
  const campoFonte = porId('fonte');
  const campoVolume = porId('volume');
  const volumeValor = porId('volumeValor');
  const campoAtivo = porId('ativo');
  const botaoSalvar = porId('btnSalvar');
  const formChime = porId('formChime');
  const chimeAtivo = porId('chimeAtivo');
  const chimeSom = porId('chimeSom');
  const chimeVolume = porId('chimeVolume');
  const chimeVolumeValor = porId('chimeVolumeValor');
  const chimeIntervalo = porId('chimeIntervalo');
  const chimeEstado = porId('chimeEstado');
  const botaoPreviaChime = porId('btnPreviaChime');
  const botaoSalvarChime = porId('btnSalvarChime');
  let alarmes = [];
  let radios = [];
  let sonsDfPlayer = [];
  let configuracaoChime = {
    ativo: false,
    som: 1,
    volume: 15,
    intervaloMinutos: 60
  };
  let idEmEdicao = null;
  function exibirMensagem(texto, tipo) {
    mensagem.textContent = texto;
    mensagem.className = "mensagem " + tipo;
    setTimeout(function () {
      mensagem.className = "mensagem";
    }, 4000);
  }
  function formatarProgramacao(alarme) {
    if (alarme.data) {
      const partes = alarme.data.split("-");
      return partes[2] + "/" + partes[1] + "/" + partes[0] +
        " às " + alarme.horario;
    }
    return alarme.horario + " · " +
      alarme.dias.map(function (dia) { return DIAS[dia]; }).join(", ");
  }
  function nomeFonte(alarme) {
    if (alarme.radioId) {
      const radio = radios.find(function (item) {
        return Number(item.id) === Number(alarme.radioId);
      });
      return radio ? "Rádio Web: " + radio.nome : "Rádio Web removida";
    }
    if (alarme.somDfPlayer) {
      const som = sonsDfPlayer.find(function (item) {
        return Number(item.id) === Number(alarme.somDfPlayer);
      });
      return som
        ? "DFPlayer: " + som.nome
        : "Som DFPlayer removido";
    }
    return "Som padrão do relógio";
  }
  function renderizar() {
    const ativos = alarmes.filter(function (alarme) { return alarme.ativo; }).length;
    resumo.textContent = alarmes.length === 0
      ? "Nenhum alarme cadastrado"
      : ativos + " de " + alarmes.length + " alarmes ativos";
    listaVazia.style.display = alarmes.length === 0 ? "block" : "none";
    corpoTabela.innerHTML = alarmes.map(function (alarme) {
      return `
        <tr>
          <td>
            <label class="interruptor">
              <input type="checkbox" ${alarme.ativo ? "checked" : ""}
                onchange="alternarAlarme(${alarme.id}, this)">
              <span class="trilho"></span>
            </label>
          </td>
          <td><span class="nome">${escaparHtml(alarme.nome)}</span></td>
          <td>${escaparHtml(formatarProgramacao(alarme))}</td>
          <td class="coluna-som">${escaparHtml(nomeFonte(alarme))}</td>
          <td class="coluna-volume">${alarme.volume}/21</td>
          <td>
            <div class="acoes-linha">
              <button type="button" class="btn-secundario" onclick="editarAlarme(${alarme.id})">Editar</button>
              <button type="button" class="btn-perigo" onclick="excluirAlarme(${alarme.id}, this)">Excluir</button>
            </div>
          </td>
        </tr>`;
    }).join("");
  }
  async function carregarDados() {
    try {
      const resultados = await Promise.all([
        requisitar("/api/alarmes"),
        requisitar("/api/radios-alarmes"),
        requisitar("/api/chime"),
        requisitar("/api/sons-dfplayer")
      ]);
      alarmes = Array.isArray(resultados[0].alarmes)
        ? resultados[0].alarmes
        : [];
      radios = Array.isArray(resultados[1]) ? resultados[1] : [];
      configuracaoChime = resultados[2];
      sonsDfPlayer = Array.isArray(resultados[3].sons)
        ? resultados[3].sons
        : [];
      console.debug(
        "[CHIME DEBUG] dados carregados",
        configuracaoChime,
        { quantidadeSons: sonsDfPlayer.length }
      );
      preencherFontes();
      preencherChime();
      renderizar();
    } catch (erro) {
      console.error(
        "[CHIME DEBUG] falha ao carregar dados iniciais",
        erro
      );
      exibirMensagem(erro.message, "erro");
    }
  }
  function preencherFontes() {
    const opcoesRadios = radios.map(function (radio) {
      return `<option value="radio:${Number(radio.id)}">${escaparHtml(radio.nome)}</option>`;
    }).join("");
    const opcoesDfPlayer = sonsDfPlayer.map(function (som) {
      return `<option value="dfplayer:${Number(som.id)}">${escaparHtml(som.nome)} — ${escaparHtml(som.arquivo)}</option>`;
    }).join("");
    campoFonte.innerHTML =
      '<option value="padrao">Som padrão do relógio</option>' +
      '<optgroup label="Rádio Web">' + opcoesRadios + '</optgroup>' +
      '<optgroup label="DFPlayer">' + opcoesDfPlayer + '</optgroup>';
  }
  function preencherChime() {
    chimeSom.innerHTML = sonsDfPlayer.map(function (som) {
      return `<option value="${Number(som.id)}">${escaparHtml(som.nome)} — ${escaparHtml(som.arquivo)}</option>`;
    }).join("");
    const somConfigurado = Number(configuracaoChime.som) || 1;
    const somExiste = sonsDfPlayer.some(function (som) {
      return Number(som.id) === somConfigurado;
    });
    if (!somExiste) {
      const opcaoAusente = document.createElement("option");
      opcaoAusente.value = String(somConfigurado);
      opcaoAusente.textContent =
        "Som " + String(somConfigurado).padStart(3, "0") +
        " (indisponível)";
      chimeSom.appendChild(opcaoAusente);
    }
    chimeAtivo.checked = Boolean(configuracaoChime.ativo);
    chimeSom.value = String(somConfigurado);
    chimeVolume.value = String(Number(configuracaoChime.volume) || 15);
    chimeVolumeValor.textContent = chimeVolume.value + "/21";
    const intervalo = Number(configuracaoChime.intervaloMinutos) || 60;
    if (!Array.from(chimeIntervalo.options).some(function (opcao) {
      return Number(opcao.value) === intervalo;
    })) {
      const opcaoIntervalo = document.createElement("option");
      opcaoIntervalo.value = String(intervalo);
      opcaoIntervalo.textContent = "A cada " + intervalo + " minutos";
      chimeIntervalo.appendChild(opcaoIntervalo);
    }
    chimeIntervalo.value = String(intervalo);
    chimeSom.disabled = sonsDfPlayer.length === 0;
    botaoPreviaChime.disabled = sonsDfPlayer.length === 0;
    chimeAtivo.disabled =
      sonsDfPlayer.length === 0 && !chimeAtivo.checked;
    chimeEstado.textContent = sonsDfPlayer.length === 0
      ? "Nenhum som disponível no DFPlayer."
      : (configuracaoChime.executando
        ? "Chime em reprodução."
        : "O alarme tem prioridade se coincidir com o disparo.");
  }
  async function salvarConfiguracaoChime(evento) {
    evento.preventDefault();
    botaoSalvarChime.disabled = true;
    botaoSalvarChime.setAttribute("aria-busy", "true");
    botaoSalvarChime.textContent = "Salvando...";
    try {
      const dadosChime = {
        ativo: chimeAtivo.checked,
        som: Number(chimeSom.value),
        volume: Number(chimeVolume.value),
        intervaloMinutos: Number(chimeIntervalo.value)
      };
      console.debug("[CHIME DEBUG] salvando", dadosChime);
      configuracaoChime = await requisitar("/api/chime", {
        method: "PUT",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(dadosChime)
      });
      console.debug("[CHIME DEBUG] configuração salva", configuracaoChime);
      preencherChime();
      exibirMensagem("Chime salvo.", "sucesso");
    } catch (erro) {
      console.error("[CHIME DEBUG] falha ao salvar", erro);
      exibirMensagem(erro.message, "erro");
    } finally {
      botaoSalvarChime.disabled = false;
      botaoSalvarChime.removeAttribute("aria-busy");
      botaoSalvarChime.textContent = "Salvar chime";
    }
  }
  async function ouvirPreviaChime() {
    botaoPreviaChime.disabled = true;
    botaoPreviaChime.setAttribute("aria-busy", "true");
    botaoPreviaChime.textContent = "Iniciando...";
    try {
      const dadosPrevia = {
        som: Number(chimeSom.value),
        volume: Number(chimeVolume.value)
      };
      console.debug("[CHIME DEBUG] solicitando prévia", dadosPrevia);
      await requisitar("/api/chime/preview", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(dadosPrevia)
      });
      console.debug("[CHIME DEBUG] prévia aceita");
      chimeEstado.textContent = "Prévia em reprodução.";
    } catch (erro) {
      console.error("[CHIME DEBUG] falha na prévia", erro);
      exibirMensagem(erro.message, "erro");
    } finally {
      botaoPreviaChime.disabled = sonsDfPlayer.length === 0;
      botaoPreviaChime.removeAttribute("aria-busy");
      botaoPreviaChime.textContent = "Ouvir prévia";
    }
  }
  function atualizarTipo() {
    const tipo = document.querySelector('input[name="tipo"]:checked').value;
    const unico = tipo === "unico";
    campoData.hidden = !unico;
    campoDias.hidden = unico;
    campoDataEntrada.required = unico;
  }
  function abrirModal(alarme) {
    form.reset();
    preencherFontes();
    idEmEdicao = alarme ? alarme.id : null;
    tituloModal.textContent = alarme ? "Editar alarme" : "Novo alarme";
    campoVolume.value = alarme ? alarme.volume : 15;
    campoAtivo.checked = alarme ? alarme.ativo : true;
    if (alarme) {
      campoNome.value = alarme.nome;
      campoHorario.value = alarme.horario;
      let valorFonte = "padrao";
      if (alarme.radioId) {
        valorFonte = "radio:" + alarme.radioId;
      } else if (alarme.somDfPlayer) {
        valorFonte = "dfplayer:" + alarme.somDfPlayer;
      }
      if (!Array.from(campoFonte.options).some(function (opcao) {
        return opcao.value === valorFonte;
      })) {
        const opcaoAusente = document.createElement("option");
        opcaoAusente.value = valorFonte;
        opcaoAusente.textContent = "Fonte ausente: " + nomeFonte(alarme);
        campoFonte.appendChild(opcaoAusente);
      }
      campoFonte.value = valorFonte;
      const tipo = alarme.data ? "unico" : "semanal";
      document.querySelector(`input[name="tipo"][value="${tipo}"]`).checked = true;
      campoDataEntrada.value = alarme.data || "";
      document.querySelectorAll('.opcao-dia input').forEach(function (entrada) {
        entrada.checked = Array.isArray(alarme.dias) && alarme.dias.includes(entrada.value);
      });
    }
    volumeValor.textContent = campoVolume.value + "/21";
    atualizarTipo();
    modal.classList.add("aberto");
    campoNome.focus();
  }
  function fecharModal() {
    modal.classList.remove("aberto");
    idEmEdicao = null;
  }
  function montarAlarmeDoFormulario() {
    const tipo = document.querySelector('input[name="tipo"]:checked').value;
    const alarme = {
      nome: campoNome.value.trim(),
      ativo: campoAtivo.checked,
      horario: campoHorario.value,
      volume: Number(campoVolume.value)
    };
    if (tipo === "unico") {
      alarme.data = campoDataEntrada.value;
    } else {
      alarme.dias = Array.from(
        document.querySelectorAll('.opcao-dia input:checked')
      ).map(function (entrada) { return entrada.value; });
      if (alarme.dias.length === 0) {
        throw new Error("Selecione pelo menos um dia da semana");
      }
    }
    if (campoFonte.value.startsWith("radio:")) {
      alarme.radioId = Number(campoFonte.value.substring(6));
    } else if (campoFonte.value.startsWith("dfplayer:")) {
      alarme.somDfPlayer = Number(campoFonte.value.substring(9));
    }
    return alarme;
  }
  async function salvarFormulario(evento) {
    evento.preventDefault();
    let alarme;
    try {
      alarme = montarAlarmeDoFormulario();
    } catch (erro) {
      exibirMensagem(erro.message, "erro");
      return;
    }
    botaoSalvar.disabled = true;
    botaoSalvar.setAttribute("aria-busy", "true");
    botaoSalvar.textContent = "Salvando...";
    try {
      const url = idEmEdicao === null
        ? "/api/alarmes"
        : "/api/alarmes?id=" + idEmEdicao;
      await requisitar(url, {
        method: idEmEdicao === null ? "POST" : "PUT",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(alarme)
      });
      fecharModal();
      await carregarDados();
      exibirMensagem("Alarme salvo.", "sucesso");
    } catch (erro) {
      exibirMensagem(erro.message, "erro");
    } finally {
      botaoSalvar.disabled = false;
      botaoSalvar.removeAttribute("aria-busy");
      botaoSalvar.textContent = "Salvar";
    }
  }
  window.editarAlarme = function (id) {
    abrirModal(alarmes.find(function (alarme) { return alarme.id === id; }));
  };
  window.alternarAlarme = async function (id, entrada) {
    const atual = alarmes.find(function (alarme) { return alarme.id === id; });
    if (!atual) return;
    const ativo = entrada.checked;
    const alterado = Object.assign({}, atual, { ativo: ativo });
    entrada.disabled = true;
    try {
      await requisitar("/api/alarmes?id=" + id, {
        method: "PUT",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(alterado)
      });
      atual.ativo = ativo;
      renderizar();
    } catch (erro) {
      await carregarDados();
      exibirMensagem(erro.message, "erro");
    } finally {
      if (entrada.isConnected) {
        entrada.disabled = false;
      }
    }
  };
  window.excluirAlarme = async function (id, botao) {
    const atual = alarmes.find(function (alarme) { return alarme.id === id; });
    if (!atual || !confirm('Excluir o alarme "' + atual.nome + '"?')) return;
    botao.disabled = true;
    botao.setAttribute("aria-busy", "true");
    botao.textContent = "Excluindo...";
    try {
      await requisitar("/api/alarmes?id=" + id, { method: "DELETE" });
      await carregarDados();
      exibirMensagem("Alarme excluído.", "sucesso");
    } catch (erro) {
      exibirMensagem(erro.message, "erro");
    } finally {
      if (botao.isConnected) {
        botao.disabled = false;
        botao.removeAttribute("aria-busy");
        botao.textContent = "Excluir";
      }
    }
  };
  porId('btnNovo').addEventListener("click", function () { abrirModal(null); });
  porId('btnFechar').addEventListener("click", fecharModal);
  porId('btnCancelarAlarme').addEventListener("click", fecharModal);
  document.querySelectorAll('input[name="tipo"]').forEach(function (entrada) {
    entrada.addEventListener("change", atualizarTipo);
  });
  campoVolume.addEventListener("input", function () {
    volumeValor.textContent = campoVolume.value + "/21";
  });
  chimeVolume.addEventListener("input", function () {
    chimeVolumeValor.textContent = chimeVolume.value + "/21";
  });
  botaoPreviaChime.addEventListener("click", ouvirPreviaChime);
  formChime.addEventListener("submit", salvarConfiguracaoChime);
  form.addEventListener("submit", salvarFormulario);
  modal.addEventListener("click", function (evento) {
    if (evento.target === modal) fecharModal();
  });
  this.sair = fecharModal;
  return carregarDados;
}

function iniciarArquivos() {
  const select = selector => document.querySelector(selector);
  const list = select('#list');
  const dialog = select('#arquivos dialog');
  const statusText = select('#status');
  const progress = select('#arquivos progress');
  const form = select('#upload');
  function size(bytes) {
    const unit = bytes >= 1048576 ? 2 : bytes >= 1024 ? 1 : 0;
    return (bytes / 1024 ** unit).toLocaleString('pt-BR', {maximumFractionDigits: 2}) + ' ' + ['B','KB','MB'][unit];
  }
  function message(text, error = false) {
    statusText.classList.toggle('error', error);
    statusText.textContent = text;
  }
  async function run(action) {
    const controls = document.querySelectorAll('#arquivos button, #arquivos input');
    controls.forEach(control => control.disabled = true);
    message('');
    try {
      await action();
    } catch (error) {
      message(error.message, true);
    } finally {
      controls.forEach(control => control.disabled = false);
      progress.hidden = true;
    }
  }
  function fileRow(file) {
    const row = select('#item').content.cloneNode(true);
    const extension = file.nome.split('.').pop();
    row.querySelector('.ext').textContent = file.nome.includes('.') && extension.length <= 5 ? extension.toUpperCase() : 'ARQ';
    row.querySelector('.name').textContent = file.nome;
    row.querySelector('.size').textContent = size(file.tamanho);
    const button = row.querySelector('button');
    if (file.excluivel === true) {
      button.setAttribute('aria-label', 'Excluir ' + file.nome);
      button.onclick = () => {
        dialog.querySelector('strong').textContent = file.nome;
        dialog.returnValue = '';
        dialog.showModal();
      };
    } else {
      const label = document.createElement('span');
      label.className = 'locked';
      label.textContent = file.excluivel === false ? 'Protegido' : 'Indisponível';
      button.replaceWith(label);
    }
    return row;
  }
  async function refresh(success = '') {
    try {
      const response = await fetch('/api/arquivos', {cache:'no-store'});
      if (!response.ok) throw new Error();
      const files = await response.json();
      select('#firmware').hidden = files.every(file => typeof file.excluivel === 'boolean');
      files.sort((a,b) => a.nome.localeCompare(b.nome, 'pt-BR'));
      list.replaceChildren(...files.map(fileRow));
      select('#summary').textContent = files.length + (files.length === 1 ? ' arquivo' : ' arquivos') +
        ' · ' + size(files.reduce((sum,file) => sum + file.tamanho, 0));
      if (!files.length) {
        const empty = document.createElement('p');
        empty.id = 'empty';
        empty.textContent = 'Nenhum arquivo armazenado.';
        list.append(empty);
      }
      message(success);
    } catch {
      select('#firmware').hidden = true;
      list.replaceChildren();
      select('#summary').textContent = '';
      throw new Error((success ? success + ' ' : '') + 'Não foi possível atualizar a lista.');
    }
  }
  dialog.onclose = () => {
    if (dialog.returnValue !== 'delete') return;
    const nome = dialog.querySelector('strong').textContent;
    run(async () => {
      const response = await fetch('/api/arquivos?' + new URLSearchParams({nome}), {method:'DELETE'});
      if (response.status !== 204) throw new Error('Não foi possível excluir ' + nome + '.');
      await refresh('Arquivo excluído.');
    });
  };
  function send(data) {
    return new Promise((resolve,reject) => {
      const request = new XMLHttpRequest();
      request.open('POST','/upload');
      request.responseType = 'json';
      request.upload.onprogress = event => {
        if (event.lengthComputable) progress.value = event.loaded * 100 / event.total;
      };
      request.onload = () => {
        if (request.status === 200 && request.response?.sucesso) resolve();
        else reject(new Error(request.response?.erro || 'Falha ao enviar o arquivo.'));
      };
      request.onerror = request.onabort = () => reject(new Error('Envio interrompido. Confira a conexão com o rádio.'));
      request.send(data);
    });
  }
  form.onsubmit = event => {
    event.preventDefault();
    const data = new FormData(form);
    run(async () => {
      progress.value = 0;
      progress.hidden = false;
      await send(data);
      form.reset();
      await refresh('Arquivo enviado.');
    });
  };
  select('#refresh').onclick = () => run(refresh);
  this.sair = () => dialog.close("cancel");
  return () => run(refresh);
}
