# Relatório v21 — LUNA KBM VI

Entrega em `entrega/v21/`, PKG Games `01.021.000`, KBM `0.39.0`. Não testada no console; nada escrito no PS5; nada publicado no GitHub. GTA alvo continua PPSA38500 v01.002.001, sem suporte 01.003.001 e sem mexer no gate/offsets/hook que funcionam, exceto a ordem do reset do acúmulo.

## O que mudou

- Detecção de veículo sem F, só leitura via DMAP; dúvida = a pé; F só TRIANGLE; F rescue removido. END manual cicla a pé/carro/moto/avião sem detecção confiável, é a única exceção WASD→R2/L2, tem aviso fixo em `/test` e sai automaticamente para a pé em overlay/menu PS, desconexão, contexto/título e retorno da detecção. Morte/respawn sem sinal provado; proxy documentado.
- Diagnóstico bruto em `/test`: `in_vehicle`, classe/vtable RVA hex, camada, modo, estado, `in_menu`, camada aprendida, idade da leitura e exportação de log. Barco/helicóptero separado/passageiro não provados pelo código.
- WASD a pé/desconhecido/overlay nunca L1/L2/R1/R2; saída travada no toque. Menu PS/contexto/desconexão soltam tudo e descartam mouse acumulado; foco inválido não trava overlay.
- Scroll sem mirar troca arma por macro L1/D-pad sem L2/R2; menu cancela macro/fila; scroll mirando zoom; mapa/menu não troca arma. E TRIANGLE puro; T=L2 sem ADS; R/V=SQUARE; Ctrl=CIRCLE; RMB veículo sem pulso L1; LMB veículo=R1; avião A/D guinada; perfil GTA6 121→102 ações.
- DPI 100..32000, raw cm/360 x10 persistido com migração, ADS só RMB físico; raw sem filtros no caminho direto; HID int32/Boot correto; analógico de reserva sem saturação imediata; Shift segurar/clique/duplo clique sem corte de 100 ms.
- F10 respeita `menu_hotkey`: BOTH/ALL abre ajustes; modo só F11 mantém F10 para deadzone com Shift.

## Testado no PC / só no PS5

Testado no PC: suíte host completa, perfil v21, HTTP, i18n, ASan/UBSan, build ELF/launcher/PKG, validação de staging/PKG e round-trip na VM. Comandos e resultados reais estão em `logs/`.

Só no PS5: instalação/abertura do PKG no 14.23, DualSense virtual, HID real do teclado/mouse, detecção/classe em carro/moto/bicicleta/barco/helicóptero/avião/passageiro, esquema real de moto/bike/avião/T/G/scroll/mapa/celular, retorno de overlay, foco no firmware e sensação cm/360/Shift. Roteiro e tabela em `README-TESTE-MIGUEL.md`.

Hashes finais em `SHA256SUMS.txt`; inventário em `INVENTARIO.txt`; arquivos alterados em `ARQUIVOS-ALTERADOS.txt`.
