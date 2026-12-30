# LUNA KBM VI v31 — teste do Miguel (compatibilidade + teclas, coleta igual)

Não é a v100 e ainda não troca ícone. A v31 arruma a matriz de
compatibilidade (só o seu combo PPSA38500 01.002.001 FW 14.23 é
"conhecido"; qualquer outra versão/firmware é só coleta, nunca
escreve) e completa o inventário de ações (161 ações, incluindo
natação e paraquedas declarados). A coleta E×F continua igual à
v29/v30 — é ela que libera o primeiro ícone real.

## Instalar
1. Backup do save. Desbloqueio normal e esperar
   `FPKG patch installed successfully`.
2. Excluir a LUNA antiga, instalar só este PKG (Jogos, 01.031.000),
   abrir sem PSN. Ficar no GTA 01.002.001 offline.
3. Confirmar que a tela guiada sobe (sem tela preta). Enter abre o GTA.

## Coletar (igual à v29/v30)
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
Foto do erro + reboot. Rollback: excluir a v31 e reinstalar o PKG
v30 guardado. A coleta é somente leitura: não escreve no jogo nem
no save.
