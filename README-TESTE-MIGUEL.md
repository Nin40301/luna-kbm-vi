# LUNA KBM VI v93 — teste do Miguel (preset de acessibilidade)

Não é a v100 e ainda não troca ícone. Faixa plug-and-play
(v81–99). Nenhum PKG novo nesta versão: o PKG da v91 que
você já tem continua sendo o de testar agora.

O que muda de verdade:

1. **Preset de acessibilidade em 1 botão**: botão "Ligar
   preset de acessibilidade (7 opções, fica salvo)" na
   tela do teste. Um toque liga de uma vez TV legível +
   mirar, correr, andar, agachar, roda de armas e
   acelerar por toque. "Desligar preset" apaga as 7 e
   volta a segurar tecla, igual à v92.
2. **Fica salvo no console**: ligou uma vez, volta ligado
   no próximo boot. Desligado é o padrão.
3. Linha **"preset acessibilidade v93"** na tela do teste
   mostra o veredito: `preset_all_on` (7/7 ligadas),
   `preset_all_off` (0/7), `preset_partial` (algumas,
   nomeando quais faltam) ou `save_pending` (salvar
   falhou, a LUNA tenta de novo sozinha). Anti-judder e
   ícones não entram no preset.

Roteiro (quando esta versão for para PKG):

1. Instalar, abrir a tela do teste (F10/F11).
2. Foto da linha v93 (esperado `preset_all_off` ou o
   parcial que você já tinha ligado na mão).
3. Apertar "Ligar preset de acessibilidade". Foto da
   linha v93 (`preset_all_on`, 7/7) e conferir as linhas
   v86–v92 todas ligadas.
4. Jogar: mirar/correr/andar/agachar/roda por toque a pé
   e acelerar por toque no carro, sem segurar tecla.
5. Reiniciar o PS5, abrir a tela do teste sem ligar nada:
   foto da linha v93 (esperado `preset_all_on` de novo).
6. Desligar o preset e confirmar que voltou a segurar
   tecla (0/7).
