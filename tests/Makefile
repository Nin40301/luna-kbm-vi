CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror -D_DEFAULT_SOURCE -pthread
CORE := ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_pad.c ../src/kbm_wheel.c ../src/kbm_gta6.c ../src/kbm_migrate.c ../src/kbm_hidfix.c ../src/kbm_dsoff.c ../src/kbm_netin.c ../src/kbm_test.c ../src/kbm_hidcompat.c ../src/kbm_luna.c ../src/kbm_prompt_icons.c ../src/kbm_v24.c ../src/kbm_v25.c ../src/kbm_v26.c ../src/kbm_v27.c ../src/kbm_v28.c ../src/kbm_prompt_render.c ../src/kbm_exf_collect.c ../src/kbm_exf_backend.c ../src/kbm_v30.c ../src/kbm_v31.c ../src/kbm_v33.c ../src/kbm_v34.c ../src/kbm_v35.c ../src/kbm_v36.c ../src/kbm_v37.c ../src/kbm_v38.c ../src/kbm_v39.c ../src/kbm_v40.c ../src/kbm_v41.c ../src/kbm_v42.c ../src/kbm_v43.c ../src/kbm_v44.c ../src/kbm_v45.c ../src/kbm_v46.c ../src/kbm_v47.c ../src/kbm_v48.c ../src/kbm_v49.c ../src/kbm_v50.c ../src/kbm_v51.c ../src/kbm_v52.c ../src/kbm_v53.c ../src/kbm_v54.c ../src/kbm_v55.c ../src/kbm_v56.c ../src/kbm_v57.c ../src/kbm_v58.c ../src/kbm_v59.c ../src/kbm_v60.c ../src/kbm_v61.c ../src/kbm_v62.c ../src/kbm_v63.c ../src/kbm_v64.c ../src/kbm_v65.c ../src/kbm_v66.c ../src/kbm_v67.c ../src/kbm_v68.c ../src/kbm_v69.c ../src/kbm_v70.c ../src/kbm_v71.c ../src/kbm_v72.c ../src/kbm_v73.c ../src/kbm_v74.c ../src/kbm_v75.c ../src/kbm_v76.c ../src/kbm_v77.c ../src/kbm_v78.c ../src/kbm_v79.c ../src/kbm_v80.c ../src/kbm_v81.c ../src/kbm_v82.c ../src/kbm_v83.c ../src/kbm_v84.c ../src/kbm_v85.c ../src/kbm_v86.c ../src/kbm_v87.c ../src/kbm_v88.c ../src/kbm_v89.c ../src/kbm_v90.c ../src/kbm_v91.c ../src/kbm_v92.c ../src/kbm_v93.c ../src/kbm_v94.c ../src/kbm_builtin_gen.c

GEN := ../src/kbm_builtin_gen.c ../src/kbm_builtin_gen.h

.PHONY: all test clean
all: test_v94 test_v93 test_v92 test_v91 test_v90 test_v89 test_v88 test_v87 test_v86 test_v85 test_v84 test_v83 test_v82 test_v81 test_v80 test_v79 test_v78 test_v77 test_v76 test_v75 test_v74 test_v73 test_v72 test_v71 test_v70 test_v69 test_v68 test_v67 test_v66 test_v65 test_v64 test_v63 test_v62 test_v61 test_v60 test_v59 test_v58 test_v57 test_v56 test_v55 test_v54 test_v53 test_v52 test_v51 test_v50 test_v49 test_v48 test_v47 test_v46 test_v45 test_v44 test_v43 test_v42 test_v41 test_v40 test_v39 test_v38 test_v37 test_v36 test_v35 test_v34 test_v33 test_v32 test_v31 test_v30 test_v29 test_v28 test_v27 test_v26 test_exf_backend test_kbm test_usbfs test_gta6_sim test_guided test_hidcompat test_luna test_prompt_icons test_v24 test_v25 test_prompt_render test_exf_collect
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
test_v51: test_v51.c ../src/kbm_v51.c ../src/kbm_v51.h ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v51.c ../src/kbm_v51.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v52: test_v52.c ../src/kbm_v52.c ../src/kbm_v52.h ../src/kbm_v51.c ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v52.c ../src/kbm_v52.c ../src/kbm_v51.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v55: test_v55.c ../src/kbm_v55.c ../src/kbm_v55.h ../src/kbm_v54.c
	$(CC) $(CFLAGS) -o $@ test_v55.c ../src/kbm_v55.c ../src/kbm_v54.c
test_v56: test_v56.c ../src/kbm_v56.c ../src/kbm_v56.h ../src/kbm_v55.c ../src/kbm_v54.c
	$(CC) $(CFLAGS) -o $@ test_v56.c ../src/kbm_v56.c ../src/kbm_v55.c ../src/kbm_v54.c
test_v57: test_v57.c ../src/kbm_v57.c ../src/kbm_v57.h ../src/kbm_v51.c ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v57.c ../src/kbm_v57.c ../src/kbm_v51.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v71: test_v71.c ../src/kbm_v71.c ../src/kbm_v71.h
	$(CC) $(CFLAGS) -o $@ test_v71.c ../src/kbm_v71.c

test_v72: test_v72.c ../src/kbm_v72.c ../src/kbm_v72.h ../src/kbm_v71.c ../src/kbm_v71.h
	$(CC) $(CFLAGS) -o $@ test_v72.c ../src/kbm_v72.c ../src/kbm_v71.c
test_v73: test_v73.c ../src/kbm_v73.c ../src/kbm_v73.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v73.c ../src/kbm_v73.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v70: test_v70.c ../src/kbm_v70.c ../src/kbm_v70.h
	$(CC) $(CFLAGS) -o $@ test_v70.c ../src/kbm_v70.c
test_v74: test_v74.c ../src/kbm_v74.c ../src/kbm_v74.h
	$(CC) $(CFLAGS) -o $@ test_v74.c ../src/kbm_v74.c
test_v75: test_v75.c ../src/kbm_v75.c ../src/kbm_v75.h
	$(CC) $(CFLAGS) -o $@ test_v75.c ../src/kbm_v75.c
test_v76: test_v76.c ../src/kbm_v76.c ../src/kbm_v76.h
	$(CC) $(CFLAGS) -o $@ test_v76.c ../src/kbm_v76.c
test_v78: test_v78.c ../src/kbm_v78.c ../src/kbm_v78.h
	$(CC) $(CFLAGS) -o $@ test_v78.c ../src/kbm_v78.c
test_v93: test_v93.c ../src/kbm_v93.c ../src/kbm_v93.h
	$(CC) $(CFLAGS) -o $@ test_v93.c ../src/kbm_v93.c
test_v94: test_v94.c ../src/kbm_v94.c ../src/kbm_v94.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v94.c ../src/kbm_v94.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v92: test_v92.c ../src/kbm_v92.c ../src/kbm_v92.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v92.c ../src/kbm_v92.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v91: test_v91.c ../src/kbm_v91.c ../src/kbm_v91.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v91.c ../src/kbm_v91.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v90: test_v90.c ../src/kbm_v90.c ../src/kbm_v90.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v90.c ../src/kbm_v90.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v89: test_v89.c ../src/kbm_v89.c ../src/kbm_v89.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v89.c ../src/kbm_v89.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v88: test_v88.c ../src/kbm_v88.c ../src/kbm_v88.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v88.c ../src/kbm_v88.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v87: test_v87.c ../src/kbm_v87.c ../src/kbm_v87.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v87.c ../src/kbm_v87.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v86: test_v86.c ../src/kbm_v86.c ../src/kbm_v86.h ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c
	$(CC) $(CFLAGS) -o $@ test_v86.c ../src/kbm_v86.c ../src/kbm_config.c ../src/kbm_custom.c ../src/kbm_engine.c ../src/kbm_keys.c ../src/kbm_luna.c ../src/kbm_builtin_gen.c
test_v85: test_v85.c ../src/kbm_v85.c ../src/kbm_v85.h
	$(CC) $(CFLAGS) -o $@ test_v85.c ../src/kbm_v85.c
test_v84: test_v84.c ../src/kbm_v84.c ../src/kbm_v84.h
	$(CC) $(CFLAGS) -o $@ test_v84.c ../src/kbm_v84.c
test_v83: test_v83.c ../src/kbm_v83.c ../src/kbm_v83.h
	$(CC) $(CFLAGS) -o $@ test_v83.c ../src/kbm_v83.c
test_v82: test_v82.c ../src/kbm_v82.c ../src/kbm_v82.h
	$(CC) $(CFLAGS) -o $@ test_v82.c ../src/kbm_v82.c
test_v81: test_v81.c ../src/kbm_v81.c ../src/kbm_v81.h
	$(CC) $(CFLAGS) -o $@ test_v81.c ../src/kbm_v81.c

test_v80: test_v80.c ../src/kbm_v80.c ../src/kbm_v80.h
	$(CC) $(CFLAGS) -o $@ test_v80.c ../src/kbm_v80.c
test_v79: test_v79.c ../src/kbm_v79.c ../src/kbm_v79.h
	$(CC) $(CFLAGS) -o $@ test_v79.c ../src/kbm_v79.c
test_v77: test_v77.c ../src/kbm_v77.c ../src/kbm_v77.h
	$(CC) $(CFLAGS) -o $@ test_v77.c ../src/kbm_v77.c
test_v69: test_v69.c ../src/kbm_v69.c ../src/kbm_v69.h
	$(CC) $(CFLAGS) -o $@ test_v69.c ../src/kbm_v69.c
test_v68: test_v68.c ../src/kbm_v68.c ../src/kbm_v68.h ../src/kbm_v66.c
	$(CC) $(CFLAGS) -o $@ test_v68.c ../src/kbm_v68.c ../src/kbm_v66.c
test_v67: test_v67.c ../src/kbm_v67.c ../src/kbm_v67.h ../src/kbm_v66.c ../src/kbm_v26.c
	$(CC) $(CFLAGS) -o $@ test_v67.c ../src/kbm_v67.c ../src/kbm_v66.c ../src/kbm_v26.c
test_v66: test_v66.c ../src/kbm_v66.c ../src/kbm_v66.h
	$(CC) $(CFLAGS) -o $@ test_v66.c ../src/kbm_v66.c
test_v65: test_v65.c ../src/kbm_v65.c ../src/kbm_v65.h ../src/kbm_v64.c ../src/kbm_v63.c
	$(CC) $(CFLAGS) -o $@ test_v65.c ../src/kbm_v65.c ../src/kbm_v64.c ../src/kbm_v63.c
test_v64: test_v64.c ../src/kbm_v64.c ../src/kbm_v64.h ../src/kbm_v63.c
	$(CC) $(CFLAGS) -o $@ test_v64.c ../src/kbm_v64.c ../src/kbm_v63.c
test_v63: test_v63.c ../src/kbm_v63.c ../src/kbm_v63.h
	$(CC) $(CFLAGS) -o $@ test_v63.c ../src/kbm_v63.c
test_v62: test_v62.c ../src/kbm_v62.c ../src/kbm_v62.h ../src/kbm_v61.c ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v62.c ../src/kbm_v62.c ../src/kbm_v61.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v61: test_v61.c ../src/kbm_v61.c ../src/kbm_v61.h ../src/kbm_v59.c ../src/kbm_v51.c ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v61.c ../src/kbm_v61.c ../src/kbm_v59.c ../src/kbm_v51.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v60: test_v60.c ../src/kbm_v60.c ../src/kbm_v60.h ../src/kbm_v59.c ../src/kbm_v51.c ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v60.c ../src/kbm_v60.c ../src/kbm_v59.c ../src/kbm_v51.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v59: test_v59.c ../src/kbm_v59.c ../src/kbm_v59.h ../src/kbm_v51.c ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v59.c ../src/kbm_v59.c ../src/kbm_v51.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v58: test_v58.c ../src/kbm_v58.c ../src/kbm_v58.h ../src/kbm_v51.c ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v58.c ../src/kbm_v58.c ../src/kbm_v51.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v54: test_v54.c ../src/kbm_v54.c ../src/kbm_v54.h
	$(CC) $(CFLAGS) -o $@ test_v54.c ../src/kbm_v54.c
test_v53: test_v53.c ../src/kbm_v53.c ../src/kbm_v53.h ../src/kbm_v52.c ../src/kbm_v51.c ../src/kbm_v31.c
	$(CC) $(CFLAGS) -o $@ test_v53.c ../src/kbm_v53.c ../src/kbm_v52.c ../src/kbm_v51.c ../src/kbm_v31.c ../src/kbm_v24.c
test_v50: test_v50.c ../src/kbm_v50.c ../src/kbm_v50.h ../src/kbm_hidcompat.c
	$(CC) $(CFLAGS) -o $@ test_v50.c ../src/kbm_v50.c ../src/kbm_hidcompat.c
test_v49: test_v49.c ../src/kbm_v49.c ../src/kbm_v49.h
	$(CC) $(CFLAGS) -o $@ test_v49.c ../src/kbm_v49.c
test_v48: test_v48.c ../src/kbm_v48.c ../src/kbm_v48.h
	$(CC) $(CFLAGS) -o $@ test_v48.c ../src/kbm_v48.c
test_v47: test_v47.c ../src/kbm_v47.c ../src/kbm_v47.h
	$(CC) $(CFLAGS) -o $@ test_v47.c ../src/kbm_v47.c
test_v46: test_v46.c ../src/kbm_v46.c ../src/kbm_v46.h
	$(CC) $(CFLAGS) -o $@ test_v46.c ../src/kbm_v46.c
test_v45: test_v45.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v45.c $(CORE)
test_v44: test_v44.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v44.c $(CORE)
test_v43: test_v43.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v43.c $(CORE)
test_v42: test_v42.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v42.c $(CORE)
test_v41: test_v41.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v41.c $(CORE)
test_v40: test_v40.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v40.c $(CORE)
test_v39: test_v39.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v39.c $(CORE)
test_v38: test_v38.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v38.c $(CORE)
test_v37: test_v37.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v37.c $(CORE)
test_v36: test_v36.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v36.c $(CORE)
test_v35: test_v35.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v35.c $(CORE)
test_v34: test_v34.c $(CORE) | $(GEN)
	$(CC) $(CFLAGS) -o $@ test_v34.c $(CORE)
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
	./test_v94
	./test_v93
	./test_v92
	./test_v91
	./test_v90
	./test_v89
	./test_v88
	./test_v87
	./test_v86
	./test_v85
	./test_v84
	./test_v83
	./test_v82
	./test_v81
	./test_v80
	./test_v79
	./test_v78
	./test_v77
	./test_v76
	./test_v75
	./test_v74
	./test_v73
	./test_v72
	./test_v71
	./test_v70
	./test_v69
	./test_v68
	./test_v67
	./test_v66
	./test_v65
	./test_v64
	./test_v63
	./test_v62
	./test_v61
	./test_v60
	./test_v59
	./test_v58
	./test_v57
	./test_v56
	./test_v55
	./test_v54
	./test_v53
	./test_v52
	./test_v51
	./test_v50
	./test_v49
	./test_v48
	./test_v47
	./test_v46
	./test_v45
	./test_v44
	./test_v43
	./test_v42
	./test_v41
	./test_v40
	./test_v39
	./test_v38
	./test_v37
	./test_v36
	./test_v35
	./test_v34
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
	rm -f test_v93 test_v92 test_v91 test_v90 test_v89 test_v88 test_v87 test_v86 test_v85 test_v84 test_v83 test_v82 test_v81 test_v80 test_v79 test_v78 test_v77 test_v76 test_v75 test_v74 test_v73 test_v72 test_v71 test_v70 test_v69 test_v68 test_v67 test_v66 test_v65 test_v64 test_v63 test_v62 test_v61 test_v60 test_v59 test_v58 test_v57 test_v56 test_v55 test_v54 test_v53 test_v52 test_v51 test_v50 test_v49 test_v48 test_v47 test_v46 test_v45 test_v44 test_v43 test_v42 test_v41 test_v40 test_v39 test_v38 test_v37 test_v36 test_v35 test_v34 test_v33 test_v32 test_v31 test_v30 test_v29 test_v28 test_v27 test_v26 test_kbm test_usbfs test_gta6_sim test_guided test_hidcompat test_luna test_prompt_icons test_v24 test_v25 test_prompt_render test_exf_collect test_exf_backend gta6_sim.log config_test.json host_server host_config.ini ui_*.png

host_server: host_server.c ../src/kbm_http.c ../src/kbm_api.c ../src/kbm_profiles_io.c $(CORE) ../src/kbm_webui_gen.h
	$(CC) $(CFLAGS) -pthread -o $@ host_server.c ../src/kbm_http.c ../src/kbm_api.c ../src/kbm_profiles_io.c $(CORE)
