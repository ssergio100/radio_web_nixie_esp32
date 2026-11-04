/* Funções compartilhadas por index.html e alarmes.html. */

function escaparHtml(texto) {
    const elemento = document.createElement("div");
    elemento.textContent = texto;

    return elemento.innerHTML;
}

async function requisitar(url, opcoes) {
    const resposta = await fetch(url, opcoes);
    const dados = await resposta.json().catch(function () { return {}; });

    if (!resposta.ok) {
        throw new Error(dados.erro || "Falha na comunicação com o rádio");
    }

    return dados;
}
