---
name: cardputer-adv
description: Desenvolver e validar o firmware Cardputer OS para o M5Stack Cardputer ADV.
---

# Cardputer ADV

- Leia o README e o livro do projeto antes de alterar funcionalidades.
- O firmware Arduino esta em `CardputerOS/CardputerOS.cpp`; mantenha a compatibilidade com a biblioteca oficial M5Cardputer e com o teclado do ADV.
- Chame `M5Cardputer.update()` regularmente e evite operacoes longas que impeçam a leitura do teclado.
- O build PlatformIO integrado usa `cardputer-adv`; o core Meshtastic e adaptado por `CardputerOS/MeshtasticApp.cpp` e `src/MeshtasticMainAdapter.cpp`. Preserve a chamada nao bloqueante ao ciclo Meshtastic.
- Nunca escolha uma regiao LoRa por defeito nem envie antes de validar regiao, estado do radio e TX. Instale a antena antes de alimentar o CAP.
- A variante Meshtastic inicializa o expansor de antena do CAP por I2C. Nao remova essa inicializacao; ao usar Sabemos, BLE fica desligado ate reiniciar.
- Para alterar ou testar a troca entre os CAPs LoRa-1262 e CC1101, consulte tambem a skill `cardputer-caps`.
- O microSD usa SPI com SCK 40, MISO 39, MOSI 14 e CS 12. Nao confunda o CS do cartao com o CS do conector de expansao.
- Nao escreva, apague nem formate o cartao sem uma funcionalidade explicitamente solicitada. Mostre erros de montagem e leitura.
- Preserve a navegacao por teclado e mantenha os limites de memoria documentados. Atualize README e livro quando os controlos ou o comportamento mudarem.
- Compile para a placa M5Cardputer e, se existir acesso a hardware, teste menu, ausencia de cartao, lista vazia e navegacao de paginas. Informe claramente quando nao houver teste no dispositivo.
