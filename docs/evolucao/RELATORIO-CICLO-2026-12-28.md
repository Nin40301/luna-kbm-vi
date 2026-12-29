# LUNA KBM VI — relatório do ciclo de autoaperfeiçoamento (2026-12-28)

Pedido do Miguel: pesquisar repositórios/funções, usar outras IAs revisoras/programadoras e ir se auto melhorando com versões uma atrás da outra, reportando progresso. Progresso marco a marco em `../PROGRESSO.md`. Nada foi escrito no PS5; nenhum binário de terceiros foi baixado/executado; LPZ só pesquisa.

## Versões criadas neste ciclo (v1–v3 preservadas)

- **v4** — calibração guiada DPI/cm360/ADS/Y na tela `/test`, saúde USB (polling/gaps/jitter), anti-tecla-presa, diagnóstico redigido, backup de config `.bak`+manifesto. ZIP SHA-256 `65e86ab95fd840ba4215ad2966ecfb39d6f89565e61202cecf23e38ed1c78666`.
- **v5** — ajustes completos em Português (BR), CORS `*` removido, token de sessão em tudo que altera estado/import/diagnóstico, fluxo app/F11→Ajustes com token. ZIP `ddb1907f903e6ed61d23198aebacc8d00d0d61d4cb2846b5f043354c9e845cba`.
- **v6** — correções das auditorias: watchdog não solta tecla segurada em silêncio saudável (bug provável em jogo), HID combinado/carry/NKRO/vendor/req_len/rearm, Host/Origin anti-rebinding, deadline anti-slowloris, `get_int` com faixa. ZIP `830baa296d40721edf626dd7eefeeba25b56f19e27762f7f3333f22b09d42219`, ELF `3bb0eb20952747e8b6cf2c8b217e92cc423a92fedd053b1baf1706cb8c256f32`.

Cada `entrega/vN/` tem ELF solto, ZIP, pasta `PPSA51258/` (ShadowMountPlus), README, CHANGELOG, INVENTARIO, SHA256SUMS (verificado), ARQUIVOS-ALTERADOS, logs e fonte alterada.

## Pesquisa e revisores

Fontes primárias e matriz em `PESQUISA-2026-12-28.md` e `MATRIZ-FUNCOES.md`. Quatro revisores independentes em `revisores/` (segurança, UX, HID/fuzz, lançamento). Destaques: Hub declara 14.00–14.42 sem teste dos mantenedores; issue de tela preta/8099 em 14.40; SDK crt1.o clang-22 crasha pré-main em 14.23 e fonte clang-18 funciona (gate G0: nosso build é LLVM 23); raw aim/LPZ só `PPSA38500` 01.002.001 comprovado; fuzz HID 1,5M iterações sem falha de memória, 25 bugs de semântica reproduzidos e em grande parte corrigidos na v6.

## Testes

Suíte host completa (guided, HID 128 checks, luna, engine, GTA sim, USB_FS, HTTP com testes negativos de token) passando em v4/v5/v6 na VM; HID/LUNA com ASan/UBSan na v6; builds ELF x86-64 FreeBSD + launcher com eboot idêntico ao da v3. **Não testado no console.**

## Limitações e próximo teste real

Firmware 14.23 não validado; abertura automática segue desligada na build segura (variante experimental só da v3); framegen não integrado; compatibilidade HID ampla não é "qualquer dispositivo" literal; title ID/versão do GTA e modelo do mouse desconhecidos. Próximo passo é hardware: testar a v6 segura sem Autoloader, GTA fechado, DualSense físico ligado no início, e reportar foto da tela `/test`/diagnóstico, modelo do mouse, title ID/versão e versões de kstuff/ShadowMountPlus. Se a porta 8099 nunca abrir, é o gate G0 (crt/clang) — sair pelo botão PS e reportar.
