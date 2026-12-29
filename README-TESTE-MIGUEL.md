# Teste v25 — Miguel (um boot só)

**O que é:** toggle **Ícones reais ON/OFF** (padrão seguro **OFF**, salvo no
console) + perfis por versão/edição/firmware + kill switch imediato.
**Ícone trocado dentro do jogo ainda NÃO existe** — falta coletar o sinal
do prompt E×F e a assinatura, e provar o renderer. A v25 deixa o controle
pronto e honesto: com toggle ON ela mostra exatamente o que falta, sem
escrever nada no jogo. Não testa a v24.

## Roteiro (um boot)
1. Backup do save. Desbloqueio normal, esperar "FPKG patch installed
   successfully".
2. Excluir a LUNA antiga, instalar só o PKG v25 (Jogos, **01.025.000**),
   abrir sem PSN. Seguir a tela guiada; Enter abre o GTA.
3. Dentro do GTA, apertar **F10/F11** → card "Ícones reais no GTA
   (triângulo→F primeiro)": deve mostrar **toggle=OFF**, perfil
   `known` (PPSA38500 01.002.001, FW 14.23) e o que falta.
4. Tocar em **"Ícones reais: OFF — tocar liga"** → vira ON, estado
   `collect`, falta sinal E×F. Marcar **"Backup do save confirmado"**
   (só se fez o backup mesmo). **Não** precisa marcar experimental
   (sua versão é a conhecida).
5. Voltar ao jogo e apertar **Ctrl+Alt+I**: toast "Icones reais OFF -
   kill switch" = desligou na hora. Apertar de novo = ON. Deixar como
   preferir; a escolha fica salva (reboot mantém).
6. Jogar 2 min normal (mirar, dirigir, F entrar/sair) e confirmar que
   nada quebrou: mira/teclas iguais à v24.

## Fotos para mandar (máx. 3)
1. **Tela F10/F11** com o card v25 (toggle/perfil/estado/falta).
2. **Toast Ctrl+Alt+I** dentro do GTA (ON ou OFF).
3. Só se travar: foto do erro.

## O que esperar
- Toggle nasce **OFF**; ON não troca ícone ainda, só arma o gate e mostra
  a falta (sinal E×F, assinatura). Isso é o esperado, não é bug.
- OFF desliga na hora (kill switch), sem reboot.
- Se perfil vier `compat`/`refused`/`unknown` no seu GTA, foto vale ouro.

## Se travar
Foto + reboot. Rollback: reinstalar o PKG v24 guardado. Nada é escrito
no jogo pela v25 (coleta + toggle + toast).
