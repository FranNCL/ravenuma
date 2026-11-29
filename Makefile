CC = gcc
LD = ld
OBJCOPY = objcopy
PYTHON = python3
OVMF_CODE ?= /usr/share/OVMF/OVMF_CODE_4M.fd
OVMF_VARS ?= /usr/share/OVMF/OVMF_VARS_4M.fd

SOURCE = src/hii-enumerator
BUILD = build
APP = $(BUILD)/cbs-list.efi
FIXTURE = $(BUILD)/ovmf-fixture.efi
EFI_CFLAGS = -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fpie -fshort-wchar \
             -m64 -mno-red-zone -maccumulate-outgoing-args -fno-stack-protector \
             -fno-asynchronous-unwind-tables -fno-unwind-tables -fno-ident
EFI_COPY = -O pei-x86-64 --subsystem efi-app --image-base 0x100000 \
           -j .text -j .rdata -j .data -j .reloc --strip-all

all: $(APP)

$(BUILD):
	mkdir -p $@

$(BUILD)/cbs-list.o: $(SOURCE)/cbs-list.c | $(BUILD)
	$(CC) $(EFI_CFLAGS) -c -o $@ $<

$(BUILD)/cbs-list.elf: $(BUILD)/cbs-list.o $(SOURCE)/efi-x64.ld
	$(LD) -T $(SOURCE)/efi-x64.ld --build-id=none -o $@ $<

$(APP): $(BUILD)/cbs-list.elf
	$(OBJCOPY) $(EFI_COPY) $< $@

verify: $(APP)
	sha256sum -c SHA256SUMS

$(BUILD)/mock-tests: tests/mock-tests.c $(SOURCE)/cbs-list.c | $(BUILD)
	$(CC) -O1 -g -Wall -Wextra -Werror -fshort-wchar -maccumulate-outgoing-args \
	      -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all \
	      -I$(SOURCE) -o $@ $<

test: $(BUILD)/mock-tests
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/mock-tests

$(BUILD)/payload.h: $(APP) tools/embed-payload.py
	$(PYTHON) tools/embed-payload.py $< $@

$(BUILD)/ovmf-fixture.o: tests/ovmf/fixture.c $(BUILD)/payload.h
	$(CC) $(EFI_CFLAGS) -I$(BUILD) -c -o $@ $<

$(BUILD)/ovmf-fixture.elf: $(BUILD)/ovmf-fixture.o tests/ovmf/fixture.ld
	$(LD) -T tests/ovmf/fixture.ld --build-id=none -o $@ $<

$(FIXTURE): $(BUILD)/ovmf-fixture.elf
	$(OBJCOPY) $(EFI_COPY) -j .bss $< $@

test-ovmf: verify $(FIXTURE)
	$(PYTHON) tools/run-ovmf.py --code "$(OVMF_CODE)" --vars "$(OVMF_VARS)" \
	    --app $(APP) --fixture $(FIXTURE) --logs $(BUILD)/ovmf

clean:
	rm -rf -- $(BUILD)

.PHONY: all verify test test-ovmf clean

FORMSET_SOURCE = src/hii-formset/cbs-formset.c
FORMSET_CORE = src/hii-formset/formset-core.h
FORMSET_APP = $(BUILD)/cbs-formset.efi
FORMSET_FIXTURE = $(BUILD)/ovmf-formset-fixture.efi

$(BUILD)/cbs-formset.o: $(FORMSET_SOURCE) $(FORMSET_CORE) | $(BUILD)
	$(CC) $(EFI_CFLAGS) -c -o $@ $<

$(BUILD)/cbs-formset.elf: $(BUILD)/cbs-formset.o $(SOURCE)/efi-x64.ld
	$(LD) -T $(SOURCE)/efi-x64.ld --build-id=none -o $@ $<

$(FORMSET_APP): $(BUILD)/cbs-formset.elf
	$(OBJCOPY) $(EFI_COPY) $< $@

formset: $(FORMSET_APP)

verify-formset: $(FORMSET_APP)
	sha256sum -c SHA256SUMS.formset

$(BUILD)/formset-tests: tests/formset-tests.c $(FORMSET_SOURCE) $(FORMSET_CORE) | $(BUILD)
	$(CC) -O1 -g -Wall -Wextra -Werror -fshort-wchar -maccumulate-outgoing-args \
	      -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -o $@ $<

test-formset: $(BUILD)/formset-tests
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/formset-tests

$(BUILD)/formset-payload.h: $(FORMSET_APP) tools/embed-payload.py
	$(PYTHON) tools/embed-payload.py $< $@

$(BUILD)/ovmf-formset-fixture.o: tests/ovmf/formset-fixture.c $(BUILD)/formset-payload.h
	$(CC) $(EFI_CFLAGS) -I$(BUILD) -c -o $@ $<

$(BUILD)/ovmf-formset-fixture.elf: $(BUILD)/ovmf-formset-fixture.o tests/ovmf/fixture.ld
	$(LD) -T tests/ovmf/fixture.ld --build-id=none -o $@ $<

$(FORMSET_FIXTURE): $(BUILD)/ovmf-formset-fixture.elf
	$(OBJCOPY) $(EFI_COPY) -j .bss $< $@

test-formset-ovmf: verify-formset $(FORMSET_FIXTURE)
	$(PYTHON) tools/run-formset-ovmf.py --code "$(OVMF_CODE)" --vars "$(OVMF_VARS)" \
	    --app $(FORMSET_APP) --fixture $(FORMSET_FIXTURE) --logs $(BUILD)/formset-ovmf

.PHONY: formset verify-formset test-formset test-formset-ovmf

VIEWER_SOURCE = src/hii-viewer/cbs-viewer.c
VIEWER_APP = $(BUILD)/cbs-viewer.efi
VIEWER_FIXTURE = $(BUILD)/ovmf-viewer-fixture.efi

$(BUILD)/cbs-viewer.o: $(VIEWER_SOURCE) $(FORMSET_CORE) | $(BUILD)
	$(CC) $(EFI_CFLAGS) -c -o $@ $<

$(BUILD)/cbs-viewer.elf: $(BUILD)/cbs-viewer.o $(SOURCE)/efi-x64.ld
	$(LD) -T $(SOURCE)/efi-x64.ld --build-id=none -o $@ $<

$(VIEWER_APP): $(BUILD)/cbs-viewer.elf
	$(OBJCOPY) $(EFI_COPY) $< $@

viewer: $(VIEWER_APP)

verify-viewer: $(VIEWER_APP)
	sha256sum -c SHA256SUMS.viewer

$(BUILD)/viewer-tests: tests/viewer-tests.c $(VIEWER_SOURCE) $(FORMSET_CORE) | $(BUILD)
	$(CC) -O1 -g -Wall -Wextra -Werror -fshort-wchar -maccumulate-outgoing-args \
	      -no-pie -fsanitize=address,undefined -fno-sanitize-recover=all -o $@ $<

test-viewer: $(BUILD)/viewer-tests
	ASAN_OPTIONS=detect_leaks=0 $(BUILD)/viewer-tests

.PHONY: viewer verify-viewer test-viewer

$(BUILD)/viewer-payload.h: $(VIEWER_APP) tools/embed-payload.py
	$(PYTHON) tools/embed-payload.py $< $@

$(BUILD)/viewer-packages.h: tests/ovmf/viewer-packages.py | $(BUILD)
	$(PYTHON) tests/ovmf/viewer-packages.py $@

$(BUILD)/ovmf-viewer-fixture.o: tests/ovmf/viewer-fixture.c $(BUILD)/viewer-payload.h $(BUILD)/viewer-packages.h
	$(CC) $(EFI_CFLAGS) -I$(BUILD) -c -o $@ $<

$(BUILD)/ovmf-viewer-fixture.elf: $(BUILD)/ovmf-viewer-fixture.o tests/ovmf/fixture.ld
	$(LD) -T tests/ovmf/fixture.ld --build-id=none -o $@ $<

$(VIEWER_FIXTURE): $(BUILD)/ovmf-viewer-fixture.elf
	$(OBJCOPY) $(EFI_COPY) -j .bss $< $@

test-viewer-ovmf: verify-viewer $(VIEWER_FIXTURE)
	$(PYTHON) tools/run-viewer-ovmf.py --code "$(OVMF_CODE)" --vars "$(OVMF_VARS)" \
	    --fixture $(VIEWER_FIXTURE) --logs $(BUILD)/viewer-ovmf

.PHONY: test-viewer-ovmf
