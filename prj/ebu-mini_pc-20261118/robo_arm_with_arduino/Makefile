# ======================== Конфигурация ========================
SKETCH      ?= main
FQBN        ?= arduino:avr:nano:cpu=atmega328old
PORT        ?= /dev/ttyUSB0
BUILD_DIR   ?= build
DIST_DIR    ?= dist

ARD_CLI     ?= arduino-cli
CLI_FLAGS   ?= --no-color

.PHONY: all help deps core libs compile upload clean size monitor

# ======================== Основные цели ========================

all: compile

help:
	@echo "Доступные цели:"
	@echo "  make deps      - обновить индекс и установить ядро arduino:avr"
	@echo "  make libs      - установить библиотеки из requirements (если есть)"
	@echo "  make compile   - скомпилировать скетч $(SKETCH)"
	@echo "  make upload    - прошить на $(PORT)"
	@echo "  make size      - показать размер прошивки"
	@echo "  make monitor   - открыть последовательный порт (picocom)"
	@echo "  make clean     - удалить $(BUILD_DIR) и $(DIST_DIR)"
	@echo ""
	@echo "Переопределяемые переменные:"
	@echo "  SKETCH=$(SKETCH)  FQBN=$(FQBN)  PORT=$(PORT)"

# ======================== Зависимости ========================

deps:
	$(ARD_CLI) $(CLI_FLAGS) core update-index
	$(ARD_CLI) $(CLI_FLAGS) core install arduino:avr

libs:
	@if [ -f requirements.txt ]; then \
		$(ARD_CLI) $(CLI_FLAGS) lib install --no-overwrite --git-url requirements.txt 2>/dev/null || true; \
		echo "Установите библиотеки вручную через: arduino-cli lib install <name>"; \
	else \
		echo "Файл requirements.txt не найден, пропускаем."; \
	fi

# ======================== Компиляция / прошивка ========================

compile:
	$(ARD_CLI) $(CLI_FLAGS) compile \
		--fqbn $(FQBN) \
		--build-path $(BUILD_DIR) \
		--output-dir $(DIST_DIR) \
		--warnings all \
		$(SKETCH)

upload: compile
	$(ARD_CLI) $(CLI_FLAGS) upload \
		-p $(PORT) \
		--fqbn $(FQBN) \
		--input-dir $(DIST_DIR) \
		$(SKETCH)

# ======================== Утилиты ========================

size: compile
	@echo "=== Размер прошивки ==="
	@ls -lh $(DIST_DIR)/*.hex 2>/dev/null || echo "Файлы .hex не найдены"
	@$(ARD_CLI) $(CLI_FLAGS) compile --fqbn $(FQBN) $(SKETCH) 2>&1 | \
		grep -E "Sketch uses|Global variables" || true

monitor:
	@command -v picocom >/dev/null 2>&1 || { echo "picocom не установлен"; exit 1; }
	picocom -b 115200 $(PORT)

clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)
