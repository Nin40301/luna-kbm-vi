# LUNA KBM VI v21 — teste do Miguel no PS5

Não testada no console. Build e testes foram só na VM. Nada foi escrito no PS5 pela VM e nada foi publicado no GitHub.

## Antes

1. Faça backup do save.
2. Desbloqueio normal e espere o kstuff ficar pronto (`FPKG patch installed successfully`).
3. Exclua a LUNA antiga e instale só este PKG, conferindo `PPSA51258` / `01.021.000` / aba Jogos.
4. Teclado e mouse USB ligados, DualSense físico ligado no começo. Abra a LUNA e siga a tela `/test`. Só desligue o DualSense físico quando a tela mandar; depois Enter para abrir o GTA.
5. GTA esperado: PPSA38500 v01.002.001, a mesma versão de sempre. Não coloque no Autoloader no primeiro teste.

## Como detecta veículo sem o F

A LUNA lê, só leitura via DMAP, o byte `inveh` do diretor de câmera e a classe pela vtable do veículo. `in_vehicle=-1` é desconhecido, `0` é a pé e `1` é veículo. A camada automática só usa essa leitura com hook do title, sem overlay e `in_vehicle>=0`. Na dúvida, fica a pé. F envia só TRIANGLE e nunca troca camada.

Sem detecção confiável, **END** cicla a pé → carro → moto → avião. END é a única exceção à regra do WASD: com camada veículo manual explicitamente ligada, W=R2 e S=L2 para dirigir. Fora do manual — a pé, desconhecido, overlay ou detecção automática a pé — WASD nunca aciona L1/L2/R1/R2. Enquanto o manual estiver ativo, `/test` mostra aviso fixo. Menu PS/overlay, desconexão, troca de contexto/título e retorno da detecção automática voltam para a pé, soltam tudo e descartam mouse acumulado. No console há notificação ao trocar; não há aviso permanente provado dentro do jogo. Morte/respawn não tem sinal provado: o proxy é foco/contexto/overlay/título/pointer/stick/pausa/desconexão/detecção retornando.

## Diagnóstico de detecção

Em `/test`, confira o bloco **DETECÇÃO (dado bruto)**: `in_vehicle`, classe/vtable RVA em hex, camada, modo automático/manual/desconhecido, estado, `in_menu`, camada aprendida e idade da leitura. Use **Exportar log de detecção** depois de passar pelas situações. O código só distingue a pé/carro/moto/avião; barco, helicóptero separado e passageiro não estão provados. Mostre o dado bruto: um byte lido sem erro ainda pode ser o byte errado.

| Situação | Esperado | in_vehicle mostrado | classe/RVA mostrada | camada/modo mostrados | OK? |
|---|---|---:|---|---|---|
| A pé | a pé/automático |  |  |  |  |
| Carro dirigindo | carro/automático |  |  |  |  |
| Moto dirigindo | moto/automático |  |  |  |  |
| Bicicleta | conferir classe/camada |  |  |  |  |
| Barco | conferir dado bruto |  |  |  |  |
| Helicóptero | conferir dado bruto |  |  |  |  |
| Avião | avião/automático |  |  |  |  |
| Passageiro | conferir dado bruto |  |  |  |  |
| Menu PS/overlay | soltar tudo; manual sai |  |  |  |  |
| Sem detecção + END carro | manual fixo; W=R2 |  |  |  |  |

## Scroll trocar arma sem mirar

Sem mirar, cada clique da rodinha dispara uma macro temporizada: L1 por 0–40 ms abre a roda, L1+D-pad esquerda/direita por 40–130 ms dá o passo, L1 por 130–190 ms e soltar L1 equipa. Cliques múltiplos entram em fila. A macro nunca emite L2/R2. Abrir menu/overlay cancela macro e fila de verdade, não pausa para retomar depois. Mirando com RMB, scroll é zoom D-pad cima/baixo e não troca arma. Em mapa/menu, scroll não troca arma.

## Checkpoints

### A pé
- WASD anda sem atirar/mirar/roda; segurar W e abrir/fechar menu PS não vira R2.
- E pega/interage só TRIANGLE; F só TRIANGLE entrar/sair.
- RMB mira, LMB atira; scroll sem mirar troca arma, scroll mirando zoom.
- T segurar conversa sem zoom ADS; R recarrega/golpe; V ameaça/golpe; Ctrl agacha; Alt não esquiva.
- Shift nos 3 modos da UI: segurar L3, clique L3, duplo clique L3. Padrão: clique.
- Informar DPI real e ajustar cm/360; padrão migrado pode ficar rápido demais.

### Veículo
- Entrar no carro: camada automática carro; W acelera, S freia/ré, A/D direção.
- RMB no veículo não guarda/saca arma por pulso L1; LMB=R1.
- Moto/bicicleta: conferir pedal/sprint, faróis, câmera e classe no diagnóstico.
- Avião: A/D guinada SQUARE/CIRCLE; conferir leme/arfagem no console.
- Barco/helicóptero/passageiro: só conferir diagnóstico bruto e anotar.

### Menu/contexto
- Menu PS com W/mouse pressionados: ao voltar, nada preso e mouse acumulado descartado.
- Desconectar/reconectar teclado ou mouse: sai do manual, volta a pé e nada fica preso.
- F10 só abre ajustes se `menu_hotkey` estiver BOTH/ALL; em modo só F11, use F11/Ctrl+Alt+M/M 3×.

## Se falhar

Pare, não reinstale várias vezes. Foto da tela do jogo e de `/test`, exporte o log de detecção e o diagnóstico redigido, anote situação, camada/modo, `in_vehicle`, classe/RVA e o que a tecla fez. Volte para v20 ou v14 preservadas se precisar jogar.
