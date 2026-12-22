# Capitulo 28 - Resumo em texto simples: o que o projeto faz hoje

[Anterior](../27-sintetizador-fala/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)

## O que vai aprender

Ver, numa tabela e em frases curtas, o que cada funcionalidade do Cardputer OS
faz, em que estado esta e como pode confirmar por si. Este capitulo nao
substitui os anteriores: serve de mapa para saber o que ja foi testado e o que
ainda falta confirmar no aparelho.

> Regra do livro: so se considera uma funcionalidade pronta quando foi vista a
> funcionar **no aparelho**. O emulador ajuda, mas nao chega. Os testes
> automaticos no computador tambem nao chegam: mostram que a logica esta certa,
> nao que o hardware responde.

```mermaid
flowchart LR
    Codigo[Codigo escrito] --> Teste[Teste no computador<br/>ou emulador]
    Teste --> Aparelho{Visto a funcionar<br/>no aparelho?}
    Aparelho -->|sim| Pronto[Pronto]
    Aparelho -->|nao| Falta[Falta confirmar<br/>no aparelho]
```

*Figura 28.1: so o passo no aparelho torna uma funcionalidade pronta.*

## 1. Estado de cada funcionalidade

| Funcionalidade | Estado | Como confirmar |
| --- | --- | --- |
| microSD com o CAP LoRa-1262 | **Verificado no aparelho.** O CAP partilha os pinos SPI com o cartao; ao manter o CS do LoRa em alto antes de montar o cartao, o arranque le as mensagens guardadas. | Arrancar com o CAP e o cartao; ver "mensagens recuperadas do microSD" no arranque. |
| Meshtastic: pagina Pacotes | **Verificado no aparelho:** a pagina abre e mostra "Ainda sem pacotes LoRa" sem trafego. Pacotes reais na zona **ainda nao foram vistos**. | Meshtastic, pagina Pacotes, com outros nos na zona. |
| Apps em tarefas proprias | **Verificado em testes automaticos e em parte no aparelho:** Nivel, Bateria, Ultrassom, Som, GPS, Localizador e Calculadora RF correm em tarefas. A Bateria ja foi medida no aparelho. | Abrir cada app e ver que os valores se atualizam sem bloquear o menu. |
| GPS (posicao) | Caminho sem Meshtastic em tarefa propria, com teste automatico. No aparelho com Meshtastic, a posicao vem do Meshtastic. **Falta um fix ao ar livre.** | Abrir o GPS ao ar livre e esperar pelo fix. |
| Mapa de Portugal | Ficheiro gerado (14 KB). Precisa do cartao microSD com `mapa-portugal.bin`. **Falta testar no aparelho.** | Abrir o GPS e premir **M**. |
| Mapa de tiles (OSM) no Meshtastic | Codigo escrito. Le as imagens de `/mapas/osm` no cartao. **Falta testar offline no aparelho.** | Meshtastic, pagina Mapa, depois de ter tiles no cartao. |
| Localizador e Calculadora RF | Logica testada no computador. **Falta confirmar no aparelho.** | Abrir as apps pelo menu e introduzir um valor. |
| Sintetizador de fala | Codigo escrito. Sem teste auditivo completo. | Definicoes: Audio Meshtastic: VOZ, depois **O** no Meshtastic. |
| Volume com Fn | Codigo escrito. Falta testar as teclas no aparelho. | Premir **Fn** com **=** e **-**. |
| Chamada com o PC (Voz) | Servidor com 18 testes automaticos a passar. O audio no aparelho teve atrasos e falhas em testes anteriores. | Abrir a app Voz e ligar ao PC. |
| LoRa e Meshtastic | Mensagens e sons de Meshtastic funcionam. Voz por LoRa **nao** transmite nesta versao. | Ver o capitulo 16 e o capitulo 26. |

## 2. Explicacao em texto simples

**Cartao microSD e CAP LoRa.** O CAP LoRa-1262 e o cartao microSD usam os mesmos
fios SPI. Durante muito tempo o cartao falhava com o CAP ligado. A causa era
simples: o radio deixava a sua linha de selecao (GPIO 5) ativa antes de o cartao
ser montado. Agora essa linha fica em alto logo no arranque, antes do cartao.
A licao para o seu proprio projeto: quando dois dispositivos partilham um
barramento, desative todos antes de ativar um.

**Apps em tarefas proprias.** Antes, o aparelho lia sensores dentro do ciclo
principal, e uma leitura lenta travava o teclado. Agora cada app lenta tem a sua
tarefa, que escreve o resultado numa caixa partilhada. O ecra le essa caixa e
nunca espera pelo sensor. As leituras do I2C passam por um mutex, para que o
teclado, o sensor de movimento e o medidor de bateria nao falem ao mesmo tempo.
O capitulo 25 explica os numeros de memoria.

**GPS.** O Cardputer le a posicao de um modulo GPS ou da posicao que o
Meshtastic recebe. Sem sinal de satelites, mostra "a aguardar posicao". Com
sinal, mostra a latitude e a longitude. A posicao expira ao fim de alguns
segundos sem novas leituras, para nao mostrar um ponto antigo como atual.

**Mapa de Portugal.** O mapa e um ficheiro no cartao microSD com as linhas de
fronteira e de costa. O aparelho le o ficheiro e desenha as linhas, com um
ponto no centro que e a sua posicao. Usa-se **+** e **-** para aproximar e
afastar. O ficheiro e pequeno, por isso cabe bem na memoria.

**Pacotes LoRa.** A pagina Pacotes da app Meshtastic lista os ultimos 12 pacotes
recebidos, de qualquer tipo: posicao, texto, telemetria. Mostra quem enviou, quem
devia receber, o tipo, a forca do sinal (dB) e a relacao sinal-ruido (SNR). Sem
outros nos na zona, a lista fica vazia, e isso e o comportamento correto.

**Sintetizador de fala.** Transforma texto em som, sem guardar o som inteiro.
Gera blocos curtos e toca-os enquanto gera o seguinte. A voz soa robotica, mas
serve para ouvir mensagens curtas do Meshtastic.

**Volume.** Com a tecla Fn e as teclas **=** ou **-**, o volume de todos os sons
sobe ou desce. O nivel fica guardado.

**Chamada com o PC.** O Cardputer e o PC falam pela rede Wi-Fi local. O audio
viaja em blocos. Quando a rede esta lenta, o som atrasa ou falha. Esse e o ponto
em aberto desta funcionalidade.

**LoRa e Meshtastic.** O modulo LoRa envia e recebe mensagens de texto pela
malha Meshtastic, sem Internet. Os sons de mensagem recebida e enviada
funcionam. A voz pela malha LoRa ainda nao esta implementada.

## 3. Como validar por si

1. Gravar a app no aparelho (capitulo 11), sem apagar o NVS nem o cartao. Grave
   apenas a app, no endereco indicado no capitulo 11.
2. Copiar `mapa-portugal.bin` para a raiz do cartao microSD.
3. Com o CAP LoRa ligado, arrancar e confirmar no ecra de arranque que o cartao
   le as mensagens guardadas.
4. Abrir o GPS ao ar livre. Esperar pelo fix. Premir **M** e confirmar se aparece o mapa.
5. No Meshtastic, abrir a pagina Pacotes. Com outros nos na zona, devem aparecer linhas.
6. Nas Definicoes, por Audio Meshtastic em VOZ. No Meshtastic, premir **O** para ouvir a ultima mensagem.
7. Premir **Fn** com **=** e **-** e ouvir o bip de cada passo.
8. Anotar o que realmente viu. Se algo falhar, o capitulo 12 explica como investigar.

[Anterior](../27-sintetizador-fala/README.md) | [Indice](../../../README.md#livro-aprender-cardputer)
