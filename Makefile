CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -g -Wall -Wextra -Werror -pthread
CPPFLAGS ?= -Iinclude -Isrc/lexer -Isrc/ast -Isrc/diag -Isrc/parser -Isrc/verify -Isrc/cli -Isrc/value -Isrc/bytecode -Isrc/lower -Isrc/opt -Isrc/gills -Isrc/vm -Isrc/aot

SRCS := src/lexer/lexer.c src/lexer/token.c \
        src/lexer/lex_util.c src/lexer/lex_keywords.c \
        src/lexer/lex_num.c src/lexer/lex_str.c \
        src/lexer/lex_raw.c src/lexer/lex_ops.c \
        src/ast/ast.c src/ast/ast_kind.c \
        src/ast/ast_dump.c src/ast/ast_dump_decl.c \
        src/ast/ast_dump_stmt.c src/ast/ast_dump_expr.c \
        src/ast/ast_dump_type.c src/ast/ast_dump_class.c \
        src/diag/diag.c \
        src/parser/parser.c src/parser/parser_util.c \
        src/parser/parser_type.c src/parser/parser_expr.c \
        src/parser/parser_args.c src/parser/parser_primary.c \
        src/parser/parser_stmt.c src/parser/parser_control.c \
        src/parser/parser_decl.c src/parser/parser_class.c \
        src/parser/parser_pattern.c src/parser/parser_diag.c \
        src/parser/parser_enum_iface.c src/parser/parser_use.c \
        src/parser/parser_native.c \
        src/verify/verify.c \
        src/verify/verify_scope.c src/verify/verify_types.c \
        src/verify/verify_check_type.c src/verify/verify_expr.c \
        src/verify/verify_call.c \
        src/verify/verify_stmt.c src/verify/verify_decl.c \
        src/verify/verify_assign.c src/verify/verify_mut.c \
        src/verify/verify_match.c src/verify/verify_infer.c \
        src/verify/verify_member.c src/verify/verify_iface.c \
        src/verify/verify_ret.c src/verify/verify_ret_scan.c \
        src/value/value.c src/value/value_print.c src/value/slice_elem.c \
        src/gills/gills.c \
        src/bytecode/bytecode.c \
        src/bytecode/neb_io.c src/bytecode/neb_write.c \
        src/bytecode/neb_read.c src/bytecode/neb_read_tables.c \
        src/lower/lower.c src/lower/lower_expr.c src/lower/lower_stmt.c src/lower/lower_select.c src/lower/lower_new.c \
        src/lower/lower_layout.c \
        src/lower/lower_lit.c src/lower/lower_for.c src/lower/lower_control.c \
        src/lower/lower_names.c src/lower/lower_class.c \
        src/lower/lower_call.c src/lower/lower_enum.c \
        src/lower/lower_match.c src/lower/lower_inline.c \
        src/lower/lower_inline_method.c src/lower/lower_loop.c \
        src/lower/lower_try.c src/lower/lower_assign.c \
        src/lower/lower_width.c src/lower/lower_raw.c \
        src/lower/lower_spawn.c src/lower/lower_shared.c \
        src/lower/lower_closure.c \
        src/opt/opt.c src/opt/fold.c src/opt/fold_eval.c \
        src/opt/scan.c src/opt/rebuild.c src/opt/dce.c src/opt/thread.c \
        src/opt/propagate.c \
        src/vm/vm.c src/vm/vm_ops.c src/vm/vm_run.c src/vm/vm_list.c \
        src/vm/vm_map.c src/vm/vm_method.c src/vm/vm_class.c \
        src/vm/vm_call.c src/vm/vm_print.c src/vm/vm_coll.c \
        src/vm/vm_obj.c src/vm/vm_enum.c src/vm/vm_gc.c \
        src/vm/vm_throw.c src/vm/vm_str.c src/vm/vm_strmethod.c \
        src/vm/vm_listmethod.c src/vm/vm_bits.c src/vm/vm_range.c \
        src/vm/vm_ptr.c src/vm/vm_slice.c src/vm/vm_slice_elem.c src/vm/vm_slice_agg.c \
        src/vm/vm_device.c \
        src/vm/vm_slice_str.c \
        src/vm/vm_dispatch.c \
        src/vm/vm_stackops.c src/vm/vm_host.c src/vm/vm_exec.c \
        src/vm/vm_out.c \
        src/vm/vm_task.c src/vm/vm_sched.c src/vm/vm_thread.c \
        src/vm/vm_thread_util.c \
        src/vm/vm_channel.c src/vm/vm_select.c src/vm/vm_select_send.c \
        src/vm/vm_shared.c src/vm/vm_sharedbuf.c \
        src/vm/vm_sharedval.c src/vm/vm_sharedval_to.c \
        src/vm/vm_atom.c src/vm/vm_closure.c src/vm/vm_lock.c \
        src/embed/blow_vm.c src/embed/blow_grant.c src/embed/blow_host.c \
        src/cli/cli_common.c src/cli/lex_cmd.c src/cli/parse_cmd.c \
        src/cli/check_cmd.c src/cli/run_cmd.c src/cli/run_neb.c \
        src/cli/cli_compile.c src/cli/build_cmd.c \
        src/cli/native_bridge.c src/cli/native_table.c src/cli/native_emit.c \
        src/cli/aot_cmd.c src/aot/aot.c src/aot/aot_expr.c \
        src/aot/aot_infer.c src/aot/aot_stmt.c src/aot/aot_loop.c src/aot/aot_list.c src/aot/aot_class.c \
        src/aot/aot_map.c src/aot/aot_map_call.c src/aot/aot_map_support.c \
        src/aot/aot_map_type.c \
        src/aot/aot_method.c src/aot/aot_enum.c \
        src/aot/aot_enum_payload.c src/aot/aot_match.c \
        src/aot/aot_iface.c src/aot/aot_iface_call.c \
        src/aot/aot_try.c \
        src/aot/aot_scan_try.c \
        src/aot/aot_arena.c \
        src/aot/aot_local.c \
        src/aot/aot_ffi.c \
        src/aot/aot_atom.c \
        src/aot/aot_thread.c src/aot/aot_thread_call.c \
        src/aot/aot_channel.c \
        src/aot/aot_select.c src/aot/aot_select_emit.c \
        src/aot/aot_shared.c \
        src/aot/aot_shared_emit.c \
        src/aot/aot_task.c src/aot/aot_task_call.c \
        src/aot/aot_strbuf.c src/aot/aot_strbuf_scan.c src/aot/aot_strbuf_emit.c \
        src/aot/aot_strbuf_assign.c \
        src/aot/aot_builtin.c \
        src/aot/aot_prelude.c src/aot/aot_fn.c src/aot/aot_fn_emit.c \
        src/aot/aot_fn_call.c src/aot/aot_call.c src/aot/aot_lambda.c \
        src/aot/aot_lambda_cap.c src/aot/aot_capture.c \
        src/aot/aot_capture_walk.c \
        src/cli/native_cc.c \
        src/cli/native_load.c src/main.c
HDRS := $(shell find include src -name '*.h' 2>/dev/null)
BIN       := blow
RUNNER    := blow-runner
EMBED_BIN := blow-embed-test
MCU_BIN   := blow-mcu-test

MCU_SRCS := src/value/value.c src/value/slice_elem.c src/gills/gills.c \
        src/bytecode/bytecode.c src/bytecode/neb_io.c \
        src/bytecode/neb_read.c src/bytecode/neb_read_tables.c \
        src/vm/vm.c src/vm/vm_ops.c src/vm/vm_run.c src/vm/vm_list.c \
        src/vm/vm_map.c src/vm/vm_method.c src/vm/vm_class.c \
        src/vm/vm_call.c src/vm/vm_print.c src/vm/vm_coll.c \
        src/vm/vm_obj.c src/vm/vm_enum.c src/vm/vm_gc.c \
        src/vm/vm_throw.c src/vm/vm_str.c src/vm/vm_strmethod.c \
        src/vm/vm_listmethod.c src/vm/vm_bits.c src/vm/vm_range.c \
        src/vm/vm_ptr.c src/vm/vm_slice.c src/vm/vm_slice_elem.c src/vm/vm_slice_agg.c \
        src/vm/vm_device.c \
        src/vm/vm_slice_str.c \
        src/vm/vm_dispatch.c \
        src/vm/vm_stackops.c src/vm/vm_host.c src/vm/vm_exec.c \
        src/vm/vm_out.c src/vm/vm_closure.c \
        src/mcu/blow_mcu.c src/mcu/mcu_stubs.c \
        src/mcu/mcu_runtime.c src/mcu/mcu_printf.c src/mcu/mcu_float.c \
        src/mcu/mcu_main.c

RUNNER_SRCS := src/value/value.c src/value/value_print.c src/value/slice_elem.c \
        src/gills/gills.c \
        src/bytecode/bytecode.c \
        src/bytecode/neb_io.c src/bytecode/neb_read.c \
        src/bytecode/neb_read_tables.c \
        src/vm/vm.c src/vm/vm_ops.c src/vm/vm_run.c src/vm/vm_list.c \
        src/vm/vm_map.c src/vm/vm_method.c src/vm/vm_class.c \
        src/vm/vm_call.c src/vm/vm_print.c src/vm/vm_coll.c \
        src/vm/vm_obj.c src/vm/vm_enum.c src/vm/vm_gc.c \
        src/vm/vm_throw.c src/vm/vm_str.c src/vm/vm_strmethod.c \
        src/vm/vm_listmethod.c src/vm/vm_bits.c src/vm/vm_range.c \
        src/vm/vm_ptr.c src/vm/vm_slice.c src/vm/vm_slice_elem.c src/vm/vm_slice_agg.c \
        src/vm/vm_device.c \
        src/vm/vm_slice_str.c \
        src/vm/vm_dispatch.c \
        src/vm/vm_stackops.c src/vm/vm_host.c src/vm/vm_exec.c \
        src/vm/vm_out.c \
        src/vm/vm_task.c src/vm/vm_sched.c src/vm/vm_thread.c \
        src/vm/vm_thread_util.c \
        src/vm/vm_channel.c src/vm/vm_select.c src/vm/vm_select_send.c \
        src/vm/vm_shared.c src/vm/vm_sharedbuf.c \
        src/vm/vm_sharedval.c src/vm/vm_sharedval_to.c \
        src/vm/vm_atom.c src/vm/vm_closure.c src/vm/vm_lock.c \
        src/cli/run_neb.c src/cli/native_load.c src/main.c

all: $(BIN) $(RUNNER)

$(BIN): $(SRCS) $(HDRS) Makefile
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $(BIN) $(SRCS) -ldl -lm

$(RUNNER): $(RUNNER_SRCS) $(HDRS) Makefile
	$(CC) $(CFLAGS) -DBLOW_PROFILE_RUNNER $(CPPFLAGS) -o $(RUNNER) \
	    $(RUNNER_SRCS) -ldl -lm

$(EMBED_BIN): $(filter-out src/main.c,$(SRCS)) tests/embed/01-host.c \
	    $(HDRS) Makefile
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $(EMBED_BIN) \
	    $(filter-out src/main.c,$(SRCS)) tests/embed/01-host.c -ldl -lm

$(MCU_BIN): $(MCU_SRCS) src/mcu/start.S include/blow_mcu.h \
	    $(HDRS) Makefile
	$(CC) -std=c11 -O2 -g -Wall -Wextra -Werror -DBLOW_PROFILE_MCU \
	    -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 \
	    -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie \
	    $(CPPFLAGS) -nostdlib -static -no-pie -Wl,-e,_start \
	    -o $(MCU_BIN) $(MCU_SRCS) src/mcu/start.S -lgcc

test: $(BIN) $(RUNNER) $(EMBED_BIN) $(MCU_BIN)
	BIN=./$(BIN) RUNNER=./$(RUNNER) EMBED=./$(EMBED_BIN) \
	    MCU=./$(MCU_BIN) sh tests/run.sh

# All four test binaries: sanitizer builds of blow, runner and embed, plus the
# normal freestanding MCU image (it has no libc, so it cannot link the
# sanitizers).
$(BIN)-asan: $(SRCS) $(HDRS) Makefile
	$(CC) $(CFLAGS) -fsanitize=address,undefined \
	    -fno-omit-frame-pointer $(CPPFLAGS) -o $@ $(SRCS) -ldl -lm

$(RUNNER)-asan: $(RUNNER_SRCS) $(HDRS) Makefile
	$(CC) $(CFLAGS) -fsanitize=address,undefined \
	    -fno-omit-frame-pointer -DBLOW_PROFILE_RUNNER $(CPPFLAGS) \
	    -o $@ $(RUNNER_SRCS) -ldl -lm

$(EMBED_BIN)-asan: $(filter-out src/main.c,$(SRCS)) tests/embed/01-host.c \
	    $(HDRS) Makefile
	$(CC) $(CFLAGS) -fsanitize=address,undefined \
	    -fno-omit-frame-pointer $(CPPFLAGS) -o $@ \
	    $(filter-out src/main.c,$(SRCS)) tests/embed/01-host.c -ldl -lm

test-asan: $(BIN)-asan $(RUNNER)-asan $(EMBED_BIN)-asan $(MCU_BIN)
	ASAN=1 BIN=./$(BIN)-asan RUNNER=./$(RUNNER)-asan \
	    EMBED=./$(EMBED_BIN)-asan MCU=./$(MCU_BIN) sh tests/run.sh

clean:
	rm -f $(BIN) $(RUNNER) $(EMBED_BIN) $(MCU_BIN) $(BIN)-asan \
	    $(RUNNER)-asan $(EMBED_BIN)-asan

.PHONY: all test test-asan clean

# Cortex-M0+ port (Raspberry Pi Pico / RP2040). This target needs the ARM
# cross compiler and is not part of the host test suite.
ARM_CC   ?= arm-none-eabi-gcc
ARM_SIZE ?= arm-none-eabi-size
MCU_ARM_DIR := build/mcu-arm
MCU_ARM_SRC ?= examples/hello.x
MCU_ARM_NEB := $(MCU_ARM_DIR)/app.neb
MCU_ARM_ELF := $(MCU_ARM_DIR)/blow-mcu.elf
MCU_ARM_SRCS := src/value/value.c src/value/slice_elem.c src/gills/gills.c \
        src/bytecode/bytecode.c src/bytecode/neb_io.c src/bytecode/neb_read.c \
        src/bytecode/neb_read_tables.c \
        src/vm/vm.c src/vm/vm_ops.c src/vm/vm_run.c src/vm/vm_list.c \
        src/vm/vm_map.c src/vm/vm_method.c src/vm/vm_class.c \
        src/vm/vm_call.c src/vm/vm_print.c src/vm/vm_coll.c \
        src/vm/vm_obj.c src/vm/vm_enum.c src/vm/vm_gc.c \
        src/vm/vm_throw.c src/vm/vm_str.c src/vm/vm_strmethod.c \
        src/vm/vm_listmethod.c src/vm/vm_bits.c src/vm/vm_range.c \
        src/vm/vm_ptr.c src/vm/vm_slice.c src/vm/vm_slice_elem.c src/vm/vm_slice_agg.c \
        src/vm/vm_device.c \
        src/vm/vm_slice_str.c \
        src/vm/vm_dispatch.c \
        src/vm/vm_stackops.c src/vm/vm_host.c src/vm/vm_exec.c \
        src/vm/vm_out.c src/vm/vm_closure.c \
        src/mcu/blow_mcu.c src/mcu/mcu_stubs.c \
        src/mcu/mcu_printf.c src/mcu/mcu_float.c \
        ports/cortex-m0/startup.c ports/cortex-m0/main.c \
        ports/cortex-m0/board_pico.c ports/cortex-m0/port.c

mcu-arm: $(BIN)
	@command -v $(ARM_CC) >/dev/null || { \
	    echo "error: $(ARM_CC) not found (install gcc-arm-none-eabi)"; \
	    exit 1; }
	@mkdir -p $(MCU_ARM_DIR)
	./$(BIN) build $(MCU_ARM_SRC) $(MCU_ARM_NEB)
	@printf '.section .rodata.blob,"a",%%progbits\n.global blow_neb\n.global blow_neb_end\nblow_neb:\n.incbin "%s"\nblow_neb_end:\n' \
	    '$(MCU_ARM_NEB)' > $(MCU_ARM_DIR)/blob.S
	$(ARM_CC) -std=c11 -Os -g -Wall -Wextra -Werror \
	    -mcpu=cortex-m0plus -mthumb -DBLOW_PROFILE_MCU \
	    -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie \
	    -fno-unwind-tables -fno-asynchronous-unwind-tables \
	    -Iports/cortex-m0/include -Iports/cortex-m0 $(CPPFLAGS) \
	    -nostdlib -T ports/cortex-m0/link.ld -Wl,--gc-sections \
	    -Wl,-Map=$(MCU_ARM_DIR)/blow-mcu.map -o $(MCU_ARM_ELF) \
	    $(MCU_ARM_SRCS) $(MCU_ARM_DIR)/blob.S -lgcc
	$(ARM_SIZE) $(MCU_ARM_ELF)

# QEMU LM3S6965EVB port: executes the VM on emulated Cortex-M3 hardware.
QEMU_ARM ?= qemu-system-arm
MCU_QEMU_DIR := build/mcu-qemu
MCU_QEMU_SRC ?= examples/hello.x
MCU_QEMU_NEB := $(MCU_QEMU_DIR)/app.neb
MCU_QEMU_ELF := $(MCU_QEMU_DIR)/blow-mcu.elf
MCU_QEMU_SRCS := $(filter-out ports/cortex-m0/board_pico.c,$(MCU_ARM_SRCS))

book:
	python3 scripts/book.py serve --port 9797

book-build:
	python3 scripts/book.py build

test-qemu: mcu-qemu
	sh ports/lm3s6965/run.sh

mcu-qemu: $(BIN)
	@command -v $(ARM_CC) >/dev/null || { \
	    echo "error: $(ARM_CC) not found (install gcc-arm-none-eabi)"; \
	    exit 1; }
	@mkdir -p $(MCU_QEMU_DIR)
	./$(BIN) build $(MCU_QEMU_SRC) $(MCU_QEMU_NEB)
	@printf '.section .rodata.blob,"a",%%progbits\n.global blow_neb\n.global blow_neb_end\nblow_neb:\n.incbin "%s"\nblow_neb_end:\n' \
	    '$(MCU_QEMU_NEB)' > $(MCU_QEMU_DIR)/blob.S
	$(ARM_CC) -std=c11 -Os -g -Wall -Wextra -Werror \
	    -mcpu=cortex-m3 -mthumb -DBLOW_PROFILE_MCU -DBLOW_MCU_HEAP_SIZE=32768 \
	    -ffreestanding -fno-builtin -fno-stack-protector -fno-pic -fno-pie \
	    -fno-unwind-tables -fno-asynchronous-unwind-tables \
	    -Iports/cortex-m0/include -Iports/lm3s6965 -Iports/cortex-m0 $(CPPFLAGS) \
	    -nostdlib -T ports/lm3s6965/link.ld -Wl,--gc-sections \
	    -Wl,-Map=$(MCU_QEMU_DIR)/blow-mcu.map -o $(MCU_QEMU_ELF) \
	    $(MCU_QEMU_SRCS) ports/lm3s6965/board.c $(MCU_QEMU_DIR)/blob.S -lgcc
	$(ARM_SIZE) $(MCU_QEMU_ELF)

