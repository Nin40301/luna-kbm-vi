# LUNA KBM VI v92 — teste do Miguel (acelerar por toque)

Não é a v100 e ainda não troca ícone. Faixa plug-and-play
(v81–99).

O que muda de verdade:

1. **Acelerar por toque (cruise)**: botão "Ligar acelerar
   por toque (fica salvo)" na tela do teste. Ligado, no
   carro/moto/barco um toque no W trava o acelerador e
   ele continua sozinho — viagem longa sem prender o
   dedo. Outro toque no W solta. **O freio sempre
   ganha**: apertar o S cancela a trava na hora e freia
   normal; o freio de mão (Espaço) também cancela.
2. **Fica salvo no console**: ligou uma vez, volta ligado
   no próximo boot. Desligado é segurar o W para
   acelerar, igual à v91. Desligado é o padrão.
3. Linha **"acelerar por toque v92"** na tela do teste
   mostra o veredito: `off_saved` (desligado), `on_saved`
   (ligado e salvo), `on_restored` (voltou ligado do
   boot anterior), `cruise_latched` (acelerador travado
   agora) ou `save_pending` (salvar falhou, a LUNA tenta
   de novo sozinha). Sair do carro, abrir menu/mapa ou
   desconectar limpa a trava sozinho — o acelerador
   nunca fica preso.

Roteiro (quando o PKG 01.092.000 for gerado, com sua
aprovação para a ferramenta de empacotamento):

1. Instalar, abrir a tela do teste (F10/F11).
2. Foto da linha v92 (esperado `off_saved`).
3. Apertar "Ligar acelerar por toque (fica salvo)".
   Foto da linha v92 (`on_saved`).
4. Entrar num carro no GTA: tocar o W uma vez e soltar.
   O carro continua acelerando sozinho; apertar o S
   cancela e freia. Repetir e soltar com outro toque no
   W. Foto da linha v92 com `cruise_latched` (tela do
   teste) prova.
5. Reiniciar o PS5, abrir a tela do teste sem ligar nada:
   foto da linha v92 (esperado `on_restored`).
6. Travar o acelerador, sair do carro e confirmar que
   nada ficou preso andando a pé.
