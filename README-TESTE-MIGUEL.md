# LUNA KBM VI v28 — teste do Miguel (coleta E×F estável)

Não é a v100 e ainda não troca ícone. A v28 faz a coleta completa
ser possível: ela salva no console a cada captura e retoma sozinha
ao reabrir/reiniciar. É essa coleta que libera a sombra (v29) e o
primeiro ícone real (v30).

## Instalar
1. Backup do save. Desbloqueio normal e esperar
   `FPKG patch installed successfully`.
2. Excluir a LUNA antiga, instalar só este PKG (Jogos, 01.028.000),
   abrir sem PSN. Ficar no GTA 01.002.001 offline.
3. Confirmar que a tela guiada sobe (sem tela preta). Enter abre o GTA.

## Coletar (você só fica parado na cena e aperta coletar)
1. No GTA, F10/F11 → seção "Coleta automática E×F". Boot = 1.
2. Seguir a cena pedida: **N** sem prompt → **E** interagir longe
   de veículo → **N** → **F** a pé na porta do carro (não entrar)
   → **N** → **V** dentro do veículo → **N** → **M** menu/mapa.
   Repetir seguindo o wizard (meta: E 20 · F 20 · negativos 10).
3. Errou a cena? Botão **"Desfazer última"** e refazer — não perde
   o resto.
4. Pode fechar a LUNA e continuar depois: a coleta fica salva e a
   tela mostra "RETOMADA DO DISCO".
5. Reiniciar o console, repetir o roteiro com **Boot = 2**.
6. Botão **"Exportar hashes/candidatos"** → mandar o arquivo
   `luna-exf-hashes-candidatos.json` + foto da tela de progresso.

## Se travar
Foto do erro + reboot. Rollback: excluir a v28 e reinstalar o PKG
v27 guardado. A coleta é somente leitura: não escreve no jogo nem
no save.
