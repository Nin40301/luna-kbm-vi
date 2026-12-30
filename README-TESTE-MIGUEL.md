# LUNA KBM VI v32 — teste do Miguel (layers reais: natação, paraquedas, barco, mapa)

Não é a v100 e ainda não troca ícone. A v32 transforma natação,
paraquedas, barco e mapa em **layers de verdade** (antes: natação e
paraquedas eram só inventário, barco usava a layer de carro e mapa
era só o modo menu detectado). Também adiciona chords Ctrl/Shift e
tap-vs-hold de verdade. A coleta E×F continua igual — é ela que
libera o primeiro ícone real.

## Instalar
1. Backup do save. Desbloqueio normal e esperar
   `FPKG patch installed successfully`.
2. Excluir a LUNA antiga, instalar só este PKG (Jogos, 01.032.000),
   abrir sem PSN. Ficar no GTA 01.002.001 offline.
3. Confirmar que a tela guiada sobe (sem tela preta). Enter abre o GTA.

## Layers novos (END cicla, B cicla em veículo)
- **END** (sem detecção ativa): a pé → carro → moto → passageiro →
  bicicleta → aéreo → **barco → natação → paraquedas → mapa** → a pé.
- **B** dentro de veículo: carro → moto → passageiro → bicicleta →
  aéreo → **barco** → a pé (nunca cai em natação dirigindo).
  B a pé continua sem trocar layer. F continua só Triângulo.
- **Natação**: WASD nada, Espaço superfície, Q mergulha, botão
  direito strafe, Shift nada rápido, E interagir. Clique esquerdo
  não atira nadando.
- **Paraquedas**: A/D/W/S dirige, Espaço abre, F solta, clique
  esquerdo atira. Botão direito não faz nada.
- **Barco**: W acelera / S freia (rampa analógica), E buzina,
  H faróis, rádio e porta-malas herdados do carro. Espaço não é
  freio de mão no barco.
- **Mapa** (layer manual ou menu detectado): WASD/setas navegam
  (D-pad), D e → índice, Enter waypoint, Esc volta, M fecha,
  Home volta ao jogador, scroll dá zoom. Número não troca arma
  atrás do mapa.

## Chords e tap-vs-hold
- **Ctrl+Tab** arma seguinte, **Shift+Tab** arma anterior
  (Tab sozinho continua roda de armas).
- **Ctrl+→/←** rádio VIP, **Ctrl+M** menu de mods, **Shift+M**
  freecam. Segure o Ctrl/Shift primeiro (ou junto).
- **G toque** = D-pad direita rápido; **G segurar** = parceiro.
- **Alt toque** = esquivar (Círculo); **Alt segurar** = trocar de
  personagem.
- **T no veículo/barco**: toque = D-pad cima rápido; segurar = falar.

## Coletar (igual à v29–v31)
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
Foto do erro + reboot. Rollback: excluir a v32 e reinstalar o PKG
v31 guardado. A coleta é somente leitura: não escreve no jogo nem
no save. Nada foi escrito no PS5 por nós.
