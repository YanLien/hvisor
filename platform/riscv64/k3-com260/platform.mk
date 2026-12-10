
BOOT_PATH        := $(image_dir)/../

$(hvisor_bin_target): elf
	@if ! command -v mkimage > /dev/null; then \
		sudo apt-get install -y u-boot-tools; \
	fi
	$(OBJCOPY) "$(hvisor_elf)" --strip-all -O binary "$(hvisor_bin).tmp"
	cp $(BOOT_PATH)hvisor.its "$(build_path)/hvisor.its.tmp"
	mkimage -f "$(build_path)/hvisor.its.tmp" "$(hvisor_bin)"
	rm -f "$(hvisor_bin).tmp" "$(build_path)/hvisor.its.tmp"
