# Teste v24 — Miguel (um boot só, sem teste de 1h)

**O que é:** correção da coleta de evidência dos ícones reais. A v23 dizia
que coletava title/versão/firmware/sinal/assinatura, mas no código só o
title era preenchido — o resto ficava vazio/desconhecido. **Não testa a
v23.** A v24 liga o que dá para coletar de verdade e mostra na tela o que
coletou e o que falta. **Ícone trocado dentro do jogo ainda NÃO existe** —
esta é a etapa de evidência corrigida, não a missão cumprida.

## Roteiro (um boot)
1. Backup do save. Desbloqueio normal, esperar "FPKG patch installed
   successfully".
2. Excluir a LUNA antiga, instalar só o PKG v24 (Jogos, **01.024.000**),
   abrir sem PSN.
3. Seguir a tela guiada; só desligar o DualSense quando mandar; Enter abre
   o GTA.
4. Entrar no GTA e esperar ~30 segundos no jogo. Vai aparecer **uma
   notificação** começando com "LUNA KBM VI: Icones reais (coleta v24):"
   mostrando jogo, versão, firmware e o que falta.
5. Se a notificação sumir rápido: F10/F11 abre a tela do app — no card
   "Mapa de prompts do GTA" tem a linha **"Evidência dos ícones reais
   (coleta)"** com os mesmos dados, atualizando sozinha.

## Fotos para mandar (máx. 3)
1. **A notificação** "Icones reais (coleta v24)" dentro do GTA — prova
   title + versão + firmware coletados no seu console.
2. **A tela F10/F11** com a linha de evidência — prova o estado completo
   (incl. o que falta).
3. Só se algo travar/der erro: foto da tela do erro.

## O que esperar ver
- jogo `PPSA38500`, versão `01.002.001` "(provada pelo codigo da camera,
  nao lida do jogo)", firmware `14.23`, estado do GTA `active`/`attached`.
- "FALTA (nao coletado): sinal do prompt E x F, assinatura unica, overlay
  SceShellUI, icone no toast, backup, aprovacao, kill switch" — isso é o
  esperado, é a parte honesta: ninguém coletou isso ainda.
- Se aparecer versão "nao coletada" ou estado `unsupported`, foto disso
  também vale ouro: significa que o código da câmera não casou.

## Se travar
Foto + reboot. Não empilha overlay/payload; um experimento por boot;
reboot reverte. Nada é escrito no jogo pela coleta (só leitura + toast de
texto).

## Etapa 1 do Claude (raw/zoom) — o que mandar de volta
Jogar hip → ADS → luneta com o mesmo movimento e 2 min a pé. Se a câmera
cair lenta, foto da tela F10/F11 (motivo + zoom) e, se der, o log com
RAW-HISTORY/AIM-TRANSITION. Ficar em 01.002.001 offline; não atualizar
para 01.003.001. Rollback: reinstalar o PKG v23 guardado.
