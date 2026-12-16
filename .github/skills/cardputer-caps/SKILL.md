---
name: cardputer-caps
description: Desenvolver e testar a troca dos CAPs LoRa-1262 e CC1101 no Cardputer ADV com o mesmo firmware.
---

# CAPs LoRa-1262 e CC1101

- Leia o README e os capitulos 16 e 23 antes de alterar o suporte dos CAPs.
- Use o firmware completo `cardputer-adv` ou `cardputer-adv-debug`: o Lite nao inclui o core Meshtastic.
- Troque o CAP e a antena apenas com toda a alimentacao desligada. Monte a antena LoRa antes de alimentar o CAP. So um CAP pode estar encaixado.
- Preserve a deteccao do CC1101 no arranque, o expansor de antena LoRa, a exclusao dos pinos do GPS e a sincronizacao do SPI partilhado com o microSD.
- Nao escolha nem altere automaticamente a regiao LoRa e nao ative TX nem transmita sem autorizacao. Uma configuracao LoRa anterior pode permitir emissoes automaticas.
- Teste ambos os CAPs apos reiniciar, sem recompilar entre trocas; verifique tambem a ausencia do CAP e o acesso ao microSD. O emulador nao substitui o teste fisico.
- Nao formate nem apague o microSD. Mostre falhas do radio e do cartao e documente explicitamente o que nao foi validado.
