awinic_8622x-y := \
  aw8624.o \
  aw8622x.o \
  haptic.o

obj-$(CONFIG_AW862XX_HAPTIC) 	+=  awinic_8622x.o

ifeq ($(CONFIG_AW862XX_HAPTIC),m)
$(info "awinic aw8622x IS BUILT AS DLKM")
BOARD_VENDOR_KERNEL_MODULES +=  $(KERNEL_MODULES_OUT)/awinic_8622x.ko
endif
