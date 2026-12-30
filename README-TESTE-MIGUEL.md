# v27 zoom/ADS medido — Miguel (NÃO é a v100, ícone ainda não troca)

**O que mudou:** mirando (ADS) e no scope, a velocidade da mira agora
segue o zoom do próprio jogo (medido da câmera, uma fonte só): quanto
mais zoom, mais lenta a mira na tela — igual PC. Antes ADS/scope
girava na mesma velocidade do hip (rápido demais na tela). Se o zoom
medido não for confiável, cai no comportamento da v26 e o log diz o
motivo (`CAMERA-ZOOM ... source=fallback reason=...`).

Sensibilidades separadas e **salvas de verdade** agora: hip (cm/360),
ADS %, scope %, veículo % e Y %. Os % são preferência sua (100 =
neutro), aplicados uma vez só sobre o zoom do jogo — não empilha.
Na primeira abertura da v27 elas voltam ao padrão atual (25 cm/360,
100%) uma única vez; depois o que você ajustar fica.

**O que NÃO mudou:** ícone de PC dentro do GTA ainda não existe
(gate/coletor da v25 intactos, toggle OFF). Histerese/um dono da v26
intactos. Mapeamento igual.

## Instalar
1. Backup do save. Desbloqueio normal, GTA 01.002.001 offline.
2. Excluir a LUNA antiga, instalar só este PKG (Jogos, **01.027.000**),
   abrir sem PSN, seguir a tela guiada; Enter abre o GTA.
3. Se der tela preta/LUNA-E04 de novo: foto + reboot e me manda.

## Testar o zoom (2 minutos)
1. Pan lento constante a pé (hip), depois mirando (RMB), depois no
   scope com zoom máximo (scroll mirando): a velocidade **na tela**
   tem que ficar parecida nos três, sem acelerar no zoom.
2. Flick no scope: para onde mirou, sem passar do alvo.
3. Veículo: olhar em volta com o mouse, velocidade normal.
4. Se quiser, ajuste ADS/scope/veículo/Y % na página de ajustes,
   feche e reabra a LUNA: tem que continuar como você deixou.

## Mandar de volta
Vídeo curto se a mira no ADS/scope ainda estiver rápida/lenta demais,
dizendo em qual passo. O log `CAMERA-ZOOM 5s` (zoom, escala, fonte,
motivo de fallback) fica no log da LUNA para eu ler depois — ele
prova se o zoom medido é o zoom de verdade no seu console.
Rollback: excluir esta LUNA e reinstalar o PKG anterior guardado.
