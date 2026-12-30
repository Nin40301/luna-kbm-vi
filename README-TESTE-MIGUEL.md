# LUNA KBM VI v30 — teste do Miguel (TV + HID, coleta igual à v29)

Não é a v100 e ainda não troca ícone. A v30 melhora a tela pra TV
(fonte maior, foco visível, botões A−/A+) e o suporte a mouse/teclado
genérico (botões MOUSE6–8, roda horizontal, teclas ABNT2). A coleta
E×F continua igual à v29 — é ela que libera o primeiro ícone real.

## Instalar
1. Backup do save. Desbloqueio normal e esperar
   `FPKG patch installed successfully`.
2. Excluir a LUNA antiga, instalar só este PKG (Jogos, 01.030.000),
   abrir sem PSN. Ficar no GTA 01.002.001 offline.
3. Confirmar que a tela guiada sobe (sem tela preta) e dá pra ler
   da distância que você joga. Enter abre o GTA.

## Coletar (igual à v29)
1. No GTA, F10/F11 → seção "Coleta automática E×F". Boot = 1.
2. Seguir a cena pedida: **N** sem prompt → **E** interagir longe
   de veículo → **N** → **F** a pé na porta do carro (não entrar)
   → **N** → **V** dentro do veículo → **N** → **M** menu/mapa.
   Repetir seguindo o wizard (meta: E 20 · F 20 · negativos 10).
3. Errou a cena? Botão **"Desfazer última"** e refazer.
4. Pode fechar e continuar depois: a coleta fica salva.
5. Reiniciar o console, repetir com **Boot = 2**.
6. Botão **"Exportar hashes/candidatos"** → mandar o arquivo
   `luna-exf-hashes-candidatos.json` + foto da tela de progresso.

## Se travar
Foto do erro + reboot. Rollback: excluir a v30 e reinstalar o PKG
v29 guardado. A coleta é somente leitura: não escreve no jogo nem
no save.
