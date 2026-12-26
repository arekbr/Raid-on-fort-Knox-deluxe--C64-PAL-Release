PYTHON   ?= python3
OSCAR64  ?= oscar64
EXOMIZER ?= exomizer
C1541    ?= c1541
NAME     := raid-on-fort-knox-deluxe
OUT      := build
PROGRAM  := $(OUT)/$(NAME)
DISK     := $(PROGRAM).d64
LOADER   := $(OUT)/krill/loader
FLAGS    := -n -O2 -g -tf=prg -tm=c64 -i=$(OUT)
REVISION := $(shell awk '$$2 == "REPOSITORY_VERSION" {print $$3}' vendor/krill/source/loader/version.inc)
KRILL    := $(shell find vendor/krill/source -type f) vendor/krill/loaderconfig.inc

ifneq ($(strip $(CC65DIR)),)
export PATH := $(CC65DIR):$(PATH)
endif
ifneq ($(strip $(PSID)),)
FLAGS += -dWITH_PSID
endif

.PHONY: all game disk test verify package smoke clean
.DELETE_ON_ERROR:

all: disk

# A second pass stores the code from $E000 inside unused bitmap memory.
# Rebuild both passes together, including when switching back from a custom tune.
game:
	@mkdir -p $(OUT)
	$(PYTHON) tools/assets.py $(OUT)
	$(PYTHON) tools/music.py $(OUT)
ifneq ($(strip $(PSID)),)
	$(PYTHON) tools/psid.py "$(PSID)" $(OUT)
endif
	"$(OSCAR64)" $(FLAGS) -dDEMO_PASS1 -o=$(OUT)/pass1.prg src/main.c
	$(PYTHON) tools/link.py extract $(OUT)/pass1 $(OUT)/demo_blob.bin
	"$(OSCAR64)" $(FLAGS) -o=$(PROGRAM).prg src/main.c
	$(PYTHON) tools/link.py verify $(OUT)/pass1 $(PROGRAM)

$(LOADER)/build/loadersymbols-c64.inc: $(KRILL) Makefile
	@mkdir -p $(OUT)/krill
	@cp -R vendor/krill/source/. $(OUT)/krill/
	+@$(MAKE) -B -C $(LOADER)/src prg INSTALL=2000 RESIDENT=0334 ZP=80 \
		EXTCONFIGPATH=../../../../vendor/krill VERSION=$(REVISION) MKDIR="mkdir -p" \
		> $(OUT)/loader.log 2>&1 || { tail -25 $(OUT)/loader.log; exit 1; }

# Keep the decompressor table clear of the stub at $0200 and loader at $0334.
$(OUT)/game.prg: game
	"$(EXOMIZER)" sfx sys -t64 -n -Di_table_addr=0x0250 -o $@ $(PROGRAM).prg > $(OUT)/game.log

$(OUT)/boot.prg: src/boot.s src/boot.cfg $(LOADER)/build/loadersymbols-c64.inc $(OUT)/game.prg tools/boot.py
	$(PYTHON) tools/boot.py $(OUT)/game.prg
	ca65 -I $(OUT) -I $(LOADER)/build --bin-include-dir $(OUT) --bin-include-dir $(LOADER)/build -o $(OUT)/boot.o src/boot.s
	ld65 -C src/boot.cfg -m $(OUT)/boot.map -Ln $(OUT)/boot.lbl -o $(OUT)/boot.raw.prg $(OUT)/boot.o
	"$(EXOMIZER)" sfx sys -t64 -n -o $@ $(OUT)/boot.raw.prg > $(OUT)/boot.log

disk: $(OUT)/boot.prg
	C1541="$(C1541)" $(PYTHON) tools/disk.py $(DISK)

test: disk
	$(PYTHON) -m unittest discover -s tests -p '*.py' -v

verify package: test
	$(PYTHON) tools/package.py $(if $(filter package,$@),--zip)

smoke: disk
	$(PYTHON) tools/smoke.py

clean:
	rm -rf build
