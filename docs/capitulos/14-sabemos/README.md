# Capitulo 14 - Noticias no Sabemos

[Anterior](../13-perifericos-externos/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../15-microsd-definicoes/README.md)

## O que vai aprender

Perceber como uma app pequena pode consultar um feed RSS por Wi-Fi, validar HTTPS e apresentar noticias num ecra de 240 x 135 sem bloquear o teclado.

![Ilustracao original do leitor Sabemos no Cardputer ADV](../../imagens/14-sabemos.svg)

*Figura 14: interface conceptual do leitor; os titulos e resumos reais sao obtidos do feed.*

## 1. Um leitor, nao um navegador completo

A app **Sabemos** consulta `https://sabemos.app/rss.xml`, o feed de noticias publicado pelo site. Mostra ate oito titulos, permite selecionar uma noticia e abrir o respetivo resumo, categoria e fonte. O texto e obtido online; nao fica guardado no microSD.

O Cardputer nao carrega a pagina HTML completa, nao executa JavaScript e nao apresenta os artigos integrais. O site Sabemos funciona como uma aplicacao web e e demasiado pesado para ser reproduzido como um navegador geral neste firmware. O RSS fornece uma alternativa leve e estruturada, mas apresenta apenas o conteudo que o feed publica.

## 2. Configurar a rede no aparelho

1. Abra **Sabemos** no launcher com `5` ou as teclas de navegacao.
2. Escreva o SSID da rede Wi-Fi e prima Enter.
3. Escreva a palavra-passe. No firmware normal o ecra mostra asteriscos.
4. Aguarde a ligacao e a sincronizacao da hora; depois o leitor carrega o feed.

O firmware agora configura o armazenamento Wi-Fi em RAM antes de ligar. As novas credenciais nao sao escritas no microSD ou na flash. Versoes anteriores podem ter guardado credenciais na flash; esta alteracao nao as apaga automaticamente. `C` permite configurar outra rede. Ao iniciar o Wi-Fi, o firmware com Meshtastic desativa o BLE usado pela app mobile; reinicie o Cardputer para voltar a usa-la. Use uma rede autorizada e nao partilhe capturas do ecra durante a introducao de dados.

Na variante **Lite experimental**, pode tambem abrir **Definicoes** e premir
`W` para procurar ate dez redes 2,4 GHz. As setas cima/baixo selecionam e Enter confirma; `R`
repete a pesquisa e `M` permite inserir manualmente uma rede oculta. A
palavra-passe comeca visivel para verificar a digitacao; `Tab` oculta ou mostra
o texto. Nao partilhe o ecra enquanto estiver visivel. Uma ligacao feita
em Definicoes nao depende da sincronizacao da hora ou do feed de noticias, e
pode ser usada depois pela app Wi-Fi CSI. Esta nova interface ainda requer
validacao fisica.

No Lite experimental, cada tentativa concluida ou falha ao iniciar acrescenta uma linha a
`/wifi-diagnostico.txt`, na raiz do microSD. O ecra mostra se o registo foi
escrito ou se o cartao, a abertura ou a escrita falharam. O ficheiro contem
apenas o resultado, tempos em milissegundos desde o arranque, estados do Wi-Fi
e o ultimo codigo de desconexao recebido durante a tentativa: nao contem SSID,
palavra-passe nem enderecos. `motivo=-1` significa que nao chegou um motivo;
eventos atrasados podem referir-se a uma tentativa anterior e um codigo
isolado nao comprova a causa. Pode ler o TXT no explorador microSD. A remocao
do cartao durante a escrita pode causar perda de dados.

O HTTPS valida o certificado do servidor com uma autoridade raiz configurada para o Sabemos. A hora e sincronizada pela rede antes da verificacao, porque o relogio do ESP32-S3 pode iniciar sem uma data valida. Se o site mudar de autoridade certificadora, a app deve indicar o erro; nao se deve contornar a verificacao TLS.

## 3. Navegar com o teclado

| Tecla | Acao |
| --- | --- |
| `5` | Abrir Sabemos a partir do launcher |
| Letras e simbolos | Escrever o SSID ou a palavra-passe |
| Enter | Confirmar cada campo ou abrir um resumo |
| Backspace | Apagar um caracter no campo; voltar no leitor |
| W / S | Escolher noticias ou deslocar o resumo |
| R | Voltar a carregar o feed ou tentar novamente apos erro |
| C | Apagar as credenciais da sessao e configurar Wi-Fi |
| Fn + Backspace | Voltar ao launcher |

Enquanto a rede liga ou o RSS e transferido, o trabalho de rede corre fora do ciclo de interface. O `loop()` continua a chamar `M5Cardputer.update()` para manter a leitura das teclas ativa. A app mostra estados de ligacao, sincronizacao, carregamento e erro; nao apresenta uma noticia antiga como se fosse uma resposta nova.

## 4. Percurso dos dados

```mermaid
flowchart LR
    Teclado[SSID e palavra-passe] --> RAM[Credenciais em RAM]
    RAM --> WiFi[Wi-Fi autorizado]
    WiFi --> Hora[Sincronizar hora]
    Hora --> TLS[Validar HTTPS]
    TLS --> RSS[Feed RSS Sabemos]
    RSS --> Parse[Extrair ate 8 titulos e resumos]
    Parse --> Tela[Lista e leitor no ecra]
```

O parser converte entidades XML e acentos comuns para caracteres que a fonte do ecra apresenta. Os titulos e resumos sao limitados para caber na memoria e no formato do Cardputer; isto e um leitor compacto, nao uma copia do site.

## 5. Erros e limites

- **A rede nao liga:** confirme o SSID, a palavra-passe e o acesso a uma rede de 2,4 GHz. Backspace cancela a tentativa; `R` inicia outra.
- **A hora nao sincroniza:** confirme se a rede permite acesso a servicos de hora. Sem hora valida, a app nao desativa a validacao HTTPS.
- **Erro HTTPS:** a app rejeita certificados que nao correspondem a autoridade configurada ou que nao estao validos para a data atual.
- **Feed vazio ou alterado:** `sabemos.app/rss.xml` pode estar indisponivel ou mudar de formato. O parser mostra erro em vez de inventar noticias.
- **Resumo curto:** o feed nao contem necessariamente o artigo completo; a app mostra apenas titulo, resumo e metadados disponibilizados.
- **Sem Internet:** Biblioteca, Sensores, Sobre, Teclado e Meshtastic continuam disponiveis. O leitor Sabemos requer Wi-Fi; BLE so volta depois de reiniciar.

Nao introduza credenciais num firmware de origem desconhecida. O projeto nao as grava, mas o firmware controla a sua leitura enquanto estao na RAM.

## 6. Exercicios

**Basico:** desenhe o percurso entre o teclado, a rede e o ecra. Indique em que ponto a palavra-passe deixa de ser necessaria depois de reiniciar.

**Intermedio:** teste uma rede sem Internet e registe o estado mostrado. Confirme que o launcher e as outras apps continuam acessiveis.

**Projeto:** proponha uma forma de guardar artigos para leitura offline sem incluir credenciais no ficheiro. Defina um limite de armazenamento e uma forma de apagar um artigo.

**Checkpoint:** explique a diferenca entre um feed RSS e um navegador web, porque a hora e necessaria para HTTPS e porque `setInsecure()` nao e uma solucao para um erro de certificado.

## Fontes para continuar

- [Pagina Sabemos](https://sabemos.app/).
- [Feed RSS Sabemos](https://sabemos.app/rss.xml).
- [Wi-Fi no ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/wifi.html).
- [Verificacao de certificados HTTPS no ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/protocols/esp_crt_bundle.html).
- [Capitulo 13: perifericos, teclado e conectividade](../13-perifericos-externos/README.md).

[Anterior](../13-perifericos-externos/README.md) | [Indice](../../../README.md#livro-aprender-cardputer) | [Seguinte](../15-microsd-definicoes/README.md)
