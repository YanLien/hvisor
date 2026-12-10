
$(hvisor_bin): elf platform/$(ARCH)/$(BOARD)/hvisor.its
	@if ! command -v mkimage > /dev/null; then \
		sudo apt-get install -y u-boot-tools; \
	fi
	@set -e; \
	tmpdir=$$(mktemp -d "$(@D)/.fit.XXXXXX"); \
	trap 'rm -rf "$$tmpdir"' EXIT; \
	$(OBJCOPY) "$(hvisor_elf)" --strip-all -O binary "$$tmpdir/hvisor.bin.tmp"; \
	cp "platform/$(ARCH)/$(BOARD)/hvisor.its" "$$tmpdir/hvisor.its"; \
	mkimage -f "$$tmpdir/hvisor.its" "$$tmpdir/hvisor.bin"; \
	mv "$$tmpdir/hvisor.bin" "$@"
