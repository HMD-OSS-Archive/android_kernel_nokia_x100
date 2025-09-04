FTS_FIRMWARE_PATH:=kernel/msm-5.4/drivers/input/touchscreen/FT8756/firmware/
PRODUCT_COPY_FILES += $(FTS_FIRMWARE_PATH)/FT8756_V08_D00_20210604_app.bin:vendor/firmware/ts/ft8756_fw_tcl.bin
PRODUCT_COPY_FILES += $(FTS_FIRMWARE_PATH)/FT8756M_FW_TM_6p67_SPI_V09_D00_20210506_app.bin:vendor/firmware/ts/ft8756_fw_tm.bin
