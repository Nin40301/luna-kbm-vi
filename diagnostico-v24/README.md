# V24 — coleta de evidência corrigida (ícones reais, etapa honesta)

A v23 prometia coleta automática de title/versão/FW/sinal/assinatura, mas
`kbm_api_prompt_icons_json()` só preenchia title_id (kbm_api.c:752-758 da
v23). A v24 liga firmware real do runtime, title real e versão inferida
do match do código da câmera (kbm_gta6.c, v01.002.001), com
`version_source=camera_code_match`. Sinal E×F, assinatura única, overlay
SceShellUI, iconUri, backup, aprovação e kill switch continuam NÃO
coletados (-1) e aparecem como faltando no toast, na tela /test e em
`GET /api/prompt_icons_state` (summary_pt). Gate fail-closed, collect-only,
nada escrito no jogo. Ícone trocado dentro do jogo ainda não existe.
