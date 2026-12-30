# LUNA KBM VI v91 — teste do Miguel (roda de armas por toque)

Não é a v100 e ainda não troca ícone. Faixa plug-and-play
(v81–99).

O que muda de verdade:

1. **Roda de armas por toque**: botão "Ligar roda de
   armas por toque (fica salvo)" na tela do teste. Ligado,
   um toque no Tab abre a roda de armas e ela fica aberta
   sem segurar — dá pra rolar o scroll e escolher com
   calma. Outro toque no Tab fecha e equipa. Ctrl+Tab e
   Shift+Tab (trocar arma) continuam funcionando e nunca
   abrem/fecham a roda sozinhos.
2. **Fica salvo no console**: ligou uma vez, volta ligado
   no próximo boot. Desligado é segurar o Tab para abrir
   a roda, igual à v90. Desligado é o padrão.
3. Linha **"roda de armas por toque v91"** na tela do
   teste mostra o veredito: `off_saved` (desligado),
   `on_saved` (ligado e salvo), `on_restored` (voltou
   ligado do boot anterior), `wheel_latched` (roda aberta
   travada agora) ou `save_pending` (salvar falhou, a LUNA
   tenta de novo sozinha). Abrir menu/mapa, trocar de
   camada ou desconectar fecha a trava sozinho — a roda
   nunca fica presa aberta.

Roteiro (quando o PKG 01.091.000 for gerado, com seu ok):

1. Instalar, abrir a tela do teste (F10/F11).
2. Foto da linha v91 (esperado `off_saved`).
3. Apertar "Ligar roda de armas por toque (fica salvo)".
   Foto da linha v91 (`on_saved`).
4. Entrar no GTA: tocar o Tab uma vez e soltar. A roda
   continua aberta sem segurar; rolar o scroll para
   escolher, tocar o Tab de novo fecha e equipa. Usar
   Ctrl+Tab para trocar de arma sem a roda travar. Foto
   da linha v91 com `wheel_latched` (tela do teste) prova.
5. Reiniciar o PS5, abrir a tela do teste sem ligar nada:
   foto da linha v91 (esperado `on_restored`).
6. Abrir a roda travada, entrar em veículo e confirmar
   que nada ficou preso; no veículo, tocar o Tab também
   trava a roda dele.
