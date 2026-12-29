# Coleta v25 — Miguel (pacote de coleta, NÃO é a v25 completa)

**O que é:** PKG único com toggle Ícones reais ON/OFF (padrão OFF),
coletor automático E×F + wizard de cenas + scanner somente leitura.
**Ícone trocado dentro do jogo ainda NÃO existe** — esta coleta é o que
falta para provar o sinal E×F e a assinatura. Nada é escrito no jogo;
a LUNA guarda só hashes/candidatos, sem dump.

## Instalar (um boot por vez)
1. Backup do save. Desbloqueio normal, esperar
   "FPKG patch installed successfully". Ficar no GTA 01.002.001 offline.
2. Excluir a LUNA antiga, instalar só este PKG (Jogos, **01.025.000**),
   abrir sem PSN, seguir a tela guiada; Enter abre o GTA.
3. Dentro do GTA: **F10/F11** → seção "Coleta automática E×F
   (somente leitura)". Boot = **1**.

## Cenas — só ficar parado e apertar "Estou na cena — coletar"
O wizard pede nesta ordem, repetindo: **N → E → N → F → N → V → N → M**
- **N** — sem prompt nenhum na tela (longe de carro/item).
- **E** — prompt de interagir/pegar visível, longe de veículo.
- **F** — a pé ao lado da porta do carro, prompt de entrar visível.
  Não entrar ainda.
- **V** — dentro do veículo.
- **M** — menu/mapa/roda de armas aberto.
Esperar cada coleta terminar antes de mudar de cena. Meta da tela:
20× E, 20× F, 10 negativos. Se errar a cena, Cancelar e repetir;
captura errada não conta como evidência.

## Segundo boot
Reiniciar o console, repetir o roteiro com Boot = **2** (mesmas cenas).
Só com 2 boots o candidato é aceito.

## Mandar de volta
1. Botão **"Exportar hashes/candidatos"** → arquivo
   `luna-exf-hashes-candidatos.json` — mandar esse arquivo.
2. Foto da tela F10/F11 com progresso/coverage e vmmap.
3. Só se travar: foto do erro.

## Se travar / rollback
Foto + reboot. Rollback: excluir esta LUNA e reinstalar o PKG v24
guardado (`app-v24/entrega/v24/`). Toggle OFF / Ctrl+Alt+I desliga
na hora; a coleta nunca escreve no jogo.
