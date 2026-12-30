CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror -D_DEFAULT_SOURCE -pthread
CORE := ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_pad.c ../src/kbm_wheel.c ../src/kbm_gta6.c ../src/kbm_migrate.c ../src/kbm_hidfix.c ../src/kbm_dsoff.c ../src/kbm_netin.c ../src/kbm_test.c ../src/kbm_hidcompat.c ../src/kbm_luna.c ../src/kbm_prompt_icons.c ../src/kbm_v24.c ../src/kbm_v25.c ../src/kbm_v26.c ../src/kbm_v27.c ../src/kbm_v28.c ../src/kbm_prompt_render.c ../src/kbm_exf_collect.c ../src/kbm_exf_backend.c ../src/kbm_v30.c ../src/kbm_v31.c ../src/kbm_v33.c ../src/kbm_builtin_gen.c

GEN := ../src/kbm_builtin_gen.c ../src/kbm_builtin_gen.h

.PHONY: all test clean
all: test_v33 test_v32 test_v31 test_v30 test_v29 test_v28 test_v27 test_v26 test_exf_backend test_kbm test_usbfs test_gta6_sim test_guided test_hidcompat test_luna test_prompt_icons test_v24 test_v25 test_prompt_render test_exf_collect
# generated sources (also done by build_wsl.sh)
../src/kbm_builtin_gen.c ../src/kbm_builtin_gen.h: ../tools/gen_builtin.py $(wildcard ../data/*.json ../data/profiles/*.json ../data/templates/*.json)
	cd .. && python3 tools/gen_builtin.py
../src/kbm_webui_gen.h: ../web/index.html ../web/play.html ../web/test.html ../tools/embed_web.py
	cd .. && python3 tools/embed_web.py
test_kbm: test_kbm.c $(CORE) ../src/hid_boot.c | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_kbm.c $(CORE) ../src/hid_boot.c
test_usbfs: test_usbfs.c ../src/kbm_usbfs.c $(CORE) fake_usb_ioctl.h | $(GEN)
	$(CC) $(CFLAGS) -DKBM_HOST_TEST -I. -o $@ test_usbfs.c ../src/kbm_usbfs.c $(CORE)
test_gta6_sim: test_gta6_sim.c ../src/kbm_gta6.c $(CORE) fake_ps5/ps5/kernel.h | $(GEN)
	$(CC) $(CFLAGS) -Ifake_ps5 -o $@ test_gta6_sim.c $(filter-out ../src/kbm_gta6.c,$(CORE)) -lm
test_guided: test_guided.c ../src/kbm_test.c ../src/kbm_test.h ../src/kbm_luna.c
	$(CC) $(CFLAGS) -o $@ test_guided.c ../src/kbm_test.c ../src/kbm_luna.c
test_hidcompat: test_hidcompat.c ../src/kbm_hidcompat.c ../src/kbm_hidcompat.h
	$(CC) $(CFLAGS) -o $@ test_hidcompat.c ../src/kbm_hidcompat.c
test_luna: test_luna.c ../src/kbm_luna.c ../src/kbm_luna.h
	$(CC) $(CFLAGS) -o $@ test_luna.c ../src/kbm_luna.c
test_prompt_icons: test_prompt_icons.c ../src/kbm_prompt_icons.c ../src/kbm_prompt_icons.h
	$(CC) $(CFLAGS) -o $@ test_prompt_icons.c ../src/kbm_prompt_icons.c
test_v24: test_v24.c ../src/kbm_v24.c ../src/kbm_v24.h
	$(CC) $(CFLAGS) -o $@ test_v24.c ../src/kbm_v24.c
test_v25: test_v25.c ../src/kbm_v25.c ../src/kbm_v25.h
	$(CC) $(CFLAGS) -o $@ test_v25.c ../src/kbm_v25.c
test_v27: test_v27.c ../src/kbm_v27.c ../src/kbm_v27.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v27.c ../src/kbm_v27.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v26: test_v26.c ../src/kbm_v26.c ../src/kbm_v26.h ../src/kbm_engine.c ../src/kbm_engine.h
	$(CC) $(CFLAGS) -o $@ test_v26.c ../src/kbm_v26.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c
test_prompt_render: test_prompt_render.c ../src/kbm_prompt_render.c ../src/kbm_prompt_render.h
	$(CC) $(CFLAGS) -o $@ test_prompt_render.c ../src/kbm_prompt_render.c
test_exf_collect: test_exf_collect.c ../src/kbm_exf_collect.c ../src/kbm_exf_collect.h ../src/kbm_prompt_render.c
	$(CC) $(CFLAGS) -o $@ test_exf_collect.c ../src/kbm_exf_collect.c ../src/kbm_prompt_render.c
test_v33: test_v33.c ../src/kbm_v33.c ../src/kbm_v33.h
	$(CC) $(CFLAGS) -o $@ test_v33.c ../src/kbm_v33.c
test_v32: test_v32.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v32.c $(CORE)
test_v31: test_v31.c ../src/kbm_v31.c ../src/kbm_v24.c
	$(CC) $(CFLAGS) -o $@ test_v31.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v30: test_v30.c ../src/kbm_v30.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c
	$(CC) $(CFLAGS) -o $@ test_v30.c ../src/kbm_v30.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c
test_v29: test_v29.c ../src/kbm_v28.c ../src/kbm_exf_backend.c ../src/kbm_exf_collect.c ../src/kbm_prompt_render.c
	$(CC) $(CFLAGS) -o $@ test_v29.c ../src/kbm_v28.c ../src/kbm_exf_backend.c ../src/kbm_exf_collect.c ../src/kbm_prompt_render.c
test_v28: test_v28.c ../src/kbm_v28.c ../src/kbm_v28.h ../src/kbm_exf_backend.c ../src/kbm_exf_collect.c ../src/kbm_prompt_render.c
	$(CC) $(CFLAGS) -o $@ test_v28.c ../src/kbm_v28.c ../src/kbm_exf_backend.c ../src/kbm_exf_collect.c ../src/kbm_prompt_render.c
test_exf_backend: test_exf_backend.c ../src/kbm_exf_backend.c ../src/kbm_exf_backend.h ../src/kbm_exf_collect.c ../src/kbm_prompt_render.c
	$(CC) $(CFLAGS) -o $@ test_exf_backend.c ../src/kbm_exf_backend.c ../src/kbm_exf_collect.c ../src/kbm_prompt_render.c
test: all
	./test_v33
	./test_v32
	./test_v31
	./test_v30
	./test_v29
	./test_v28
	./test_v27
	./test_v26
	./test_prompt_render
	./test_exf_collect
	./test_exf_backend
	./test_v25
	./test_v24
	./test_prompt_icons
	./test_guided
	./test_hidcompat
	./test_luna
	./test_kbm
	./test_gta6_sim > gta6_sim.log && tail -1 gta6_sim.log
	python3 -c "import json;d=json.load(open('config_test.json'));e=d['edit'];assert len(d['profiles'])>=7 and e['id']=='requiem' and any(a['id']=='ps' and a['keys']==['LGUI','RGUI'] for a in e['actions']);print('PASS: config JSON parses,',len(d['profiles']),'profiles')"
	./test_usbfs
	python3 test_profile_v22.py
clean:
	rm -f test_v33 test_v32 test_v31 test_v30 test_v29 test_v28 test_v27 test_v26 test_kbm test_usbfs test_gta6_sim test_guided test_hidcompat test_luna test_prompt_icons test_v24 test_v25 test_prompt_render test_exf_collect test_exf_backend gta6_sim.log config_test.json host_server host_config.ini ui_*.png

host_server: host_server.c ../src/kbm_http.c ../src/kbm_api.c ../src/kbm_profiles_io.c $(CORE) ../src/kbm_webui_gen.h
	$(CC) $(CFLAGS) -pthread -o $@ host_server.c ../src/kbm_http.c ../src/kbm_api.c ../src/kbm_profiles_io.c $(CORE)
