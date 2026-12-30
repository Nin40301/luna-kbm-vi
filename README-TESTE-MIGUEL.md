# LUNA KBM VI v94 — teste do Miguel (freio por toque)

Não é a v100 e ainda não troca ícone. Faixa plug-and-play
(v81–99). Nenhum PKG novo nesta versão: o PKG da v91 que
você já tem continua sendo o de testar agora.

O que muda de verdade:

1. **Freio por toque**: botão "Ligar freio por toque
   (fica salvo)" na tela do teste. Ligado, no carro/moto/
   barco um toque no S trava o freio/ré e você pode
   soltar a tecla; outro toque no S solta. Apertar o W
   (acelerador) ou o Espaço (freio de mão) também solta
   na hora. Desligado é o padrão: segurar o S freia,
   igual à v93.
2. **Junto com acelerar por toque**: tocar W vai, tocar
   S para. Nunca os dois travados ao mesmo tempo.
3. **Preset de acessibilidade agora tem 8 opções**: TV
   legível + os 7 por toque (mirar, correr, andar,
   agachar, roda de armas, acelerar e freio).
4. Linha **"freio por toque v94"** na tela do teste
   mostra o veredito: `brake_latched` (freio travado),
   `on_saved`/`on_restored` (ligado e salvo / voltou do
   boot anterior), `off_saved` ou `save_pending` (salvar
   falhou, a LUNA tenta de novo sozinha).

Roteiro (quando esta versão for para PKG):

1. Instalar, abrir a tela do teste (F10/F11).
2. Foto da linha v94 (esperado `off_saved`).
3. Ligar o freio por toque (ou o preset de 8 opções).
   Entrar num carro, tocar o S e soltar: foto da linha
   v94 (`brake_latched`) com o carro freando/dando ré
   sem segurar tecla.
4. Apertar o W: o freio solta e o carro sai. Tocar o S
   de novo trava, tocar de novo solta.
5. Reiniciar o PS5, abrir a tela do teste sem ligar
   nada: foto da linha v94 (esperado `on_restored`).
6. Desligar e confirmar que voltou a segurar o S.
