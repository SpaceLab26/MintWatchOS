# Desktop preview of the MintOS UI. Needs an LVGL 9.3 checkout:
#   make LVGL_DIR=/path/to/lvgl
LVGL_DIR ?= ../../.lvgl
FW = ../../MintWatch
CFLAGS = -O1 -g -I$(FW) -I$(LVGL_DIR)/.. -I$(LVGL_DIR) -DLV_CONF_INCLUDE_SIMPLE -DMINT_SIM \
         -Wall -Wno-unused-function -Wno-missing-field-initializers
LVGL_SRC = $(shell find $(LVGL_DIR)/src -name '*.c')
FW_C = $(wildcard $(FW)/font_*.c)
FW_CPP = $(FW)/app_state.cpp $(wildcard $(FW)/ui_*.cpp)
OBJ = $(patsubst %,build/%.o,$(notdir $(LVGL_SRC) $(FW_C) $(FW_CPP) hal_sim.c sim_main.c))
VPATH = $(sort $(dir $(LVGL_SRC))) $(FW) .

sim: $(OBJ)
	g++ -o $@ $^ -lm
build/%.c.o: %.c | build
	gcc $(CFLAGS) -c $< -o $@
build/%.cpp.o: %.cpp | build
	g++ $(CFLAGS) -std=c++17 -c $< -o $@
build:
	mkdir -p build out
clean:
	rm -rf build sim out
