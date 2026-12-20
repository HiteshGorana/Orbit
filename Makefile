CC = xcrun clang
FLAGS = -std=c17 -D_DARWIN_C_SOURCE -fblocks -Wall -Wextra -Werror -Wno-deprecated-declarations -Isrc -Ivendor -O2
LIBS = -framework CoreMedia -framework CoreVideo -framework CoreText -framework ImageIO -framework Cocoa -framework ServiceManagement -framework Carbon -framework ApplicationServices -lobjc
SIGN_IDENTITY ?= Logid-C Dev
APP = build/Orbit.app
BIN = $(APP)/Contents/MacOS/Orbit
RESOURCES = resources/Orbit.icns resources/PatrickHand-Regular.ttf resources/PatrickHand-OFL.txt \
            resources/Excalifont-Regular.ttf resources/Excalifont-OFL.txt
SOURCES := $(sort $(shell find src -name '*.c'))
HEADERS := $(sort $(shell find src -name '*.h'))

# The manager fixtures include main.c and windows.c to substitute macOS callbacks.
CONFIG_SOURCES := src/config/config.c src/config/shortcuts.c vendor/toml.c
GEOMETRY_SOURCES := src/tiling/layout/layout_constraints.c src/tiling/tree.c
MODEL_SOURCES := src/shared/child.c $(GEOMETRY_SOURCES) src/recovery.c $(CONFIG_SOURCES)
MANAGER_TEST_SOURCES := $(filter-out src/main.c src/tiling/windows.c,$(SOURCES)) vendor/toml.c
# Profiling fixtures compile the tree and recovery code under instrumentation.
PROFILE_SOURCES := $(filter-out src/tiling/tree.c src/recovery.c,$(MANAGER_TEST_SOURCES))
WORKER_TEST_SOURCES := $(filter-out src/main.c src/screenshots/capture.c,$(SOURCES)) vendor/toml.c

all: $(BIN)

.PHONY: onboarding
onboarding: all
	"$(BIN)" --preview-onboarding

$(BIN): $(SOURCES) $(HEADERS) vendor/toml.* Info.plist $(RESOURCES) Makefile
	@mkdir -p "$(dir $(APP))"
	@set -eu; \
	stage=$$(mktemp -d "$(dir $(APP)).orbit.XXXXXX"); \
	trap 'rm -rf "$$stage"' EXIT; \
	app="$$stage/Orbit.app"; \
	mkdir -p "$$app/Contents/MacOS" "$$app/Contents/Resources"; \
	cp Info.plist "$$app/Contents/"; \
	cp $(RESOURCES) "$$app/Contents/Resources/"; \
	$(CC) $(FLAGS) $(SOURCES) vendor/toml.c $(LIBS) -o "$$app/Contents/MacOS/Orbit"; \
	codesign --force --sign "$(SIGN_IDENTITY)" --identifier local.orbit.manager "$$app"; \
	codesign --verify --strict "$$app"; \
	mkdir -p "$(@D)" "$(APP)/Contents/_CodeSignature" "$(APP)/Contents/Resources"; \
	mv -f "$$app/Contents/Info.plist" "$(APP)/Contents/"; \
	mv -f "$$app/Contents/Resources/"* "$(APP)/Contents/Resources/"; \
	mv -f "$$app/Contents/_CodeSignature/CodeResources" "$(APP)/Contents/_CodeSignature/"; \
	mv -f "$$app/Contents/MacOS/Orbit" "$@"
	codesign --verify --strict "$(APP)"
.PHONY: crop-test
crop-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/crop.c -framework CoreGraphics -o build/crop-test
	UBSAN_OPTIONS=halt_on_error=1 build/crop-test

.PHONY: text-test
text-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/text_format.c $(LIBS) -o build/text-test
	UBSAN_OPTIONS=halt_on_error=1 build/text-test

.PHONY: toolbar-test
toolbar-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/toolbar.c -framework CoreGraphics -o build/toolbar-test
	UBSAN_OPTIONS=halt_on_error=1 build/toolbar-test

.PHONY: readout-test
readout-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/readout.c -framework CoreText -framework CoreFoundation -framework CoreGraphics -o build/readout-test
	UBSAN_OPTIONS=halt_on_error=1 build/readout-test

.PHONY: export-test
export-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/export.c -framework ImageIO -framework CoreFoundation -framework CoreGraphics -o build/export-test
	UBSAN_OPTIONS=halt_on_error=1 build/export-test

.PHONY: drawing-test
drawing-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/drawing.c -framework CoreFoundation -framework CoreGraphics -o build/drawing-test
	UBSAN_OPTIONS=halt_on_error=1 build/drawing-test

.PHONY: scroll-test
scroll-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/scroll.c -framework CoreGraphics -o build/scroll-test
	UBSAN_OPTIONS=halt_on_error=1 build/scroll-test

.PHONY: architecture-test
architecture-test:
	mkdir -p build
	$(CC) $(FLAGS) -MM $(SOURCES) > build/architecture.d
	@awk -v sources="$(SOURCES)" -v headers="$(HEADERS)" -f tests/architecture/architecture.awk build/architecture.d

.PHONY: clipboard-bench
clipboard-bench:
	mkdir -p build
	$(CC) $(FLAGS) tests/clipboard/clipboard.c $(MANAGER_TEST_SOURCES) $(LIBS) -o build/clipboard-bench
	build/clipboard-bench --measure

.PHONY: clipboard-test
clipboard-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/clipboard/clipboard.c $(MANAGER_TEST_SOURCES) $(LIBS) -o build/clipboard-test
	UBSAN_OPTIONS=halt_on_error=1 build/clipboard-test

.PHONY: screenshot-unit-test onboarding-test tiling-test recovery-test config-test
test: architecture-test screenshot-unit-test onboarding-test tiling-test recovery-test config-test

screenshot-unit-test: crop-test text-test toolbar-test readout-test export-test drawing-test scroll-test

onboarding-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/onboarding/practice.c src/onboarding/onboarding.c $(CONFIG_SOURCES) $(LIBS) -o build/onboarding-test
	UBSAN_OPTIONS=halt_on_error=1 build/onboarding-test

tiling-test:
	mkdir -p build
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/tiling/geometry.c $(GEOMETRY_SOURCES) $(LIBS) -o build/geometry-test
	UBSAN_OPTIONS=halt_on_error=1 build/geometry-test
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/tiling/model.c $(MODEL_SOURCES) $(LIBS) -o build/model-test
	UBSAN_OPTIONS=halt_on_error=1 build/model-test

recovery-test:
	mkdir -p build
	$(CC) $(FLAGS) tests/integration/ipc.c src/shared/child.c $(LIBS) -o build/ipc-test
	build/ipc-test
	ORBIT_WORKER_EXIT=1 build/ipc-test

config-test: all
	$(BIN) --check-config tests/fixtures/example.toml >/dev/null
	$(BIN) --check-config tests/fixtures/tree.toml >/dev/null
	@status=0; $(BIN) --check-config tests/fixtures/invalid.toml || status=$$?; test "$$status" -eq 1
	@status=0; $(BIN) --check-config tests/fixtures/empty-main.toml || status=$$?; test "$$status" -eq 1
	@echo "Configuration fixtures passed"
.PHONY: all test

# AppKit suites use the foreground desktop. Serialize even under make -j.
.PHONY: verify
verify: test
	python3 -B tests/performance/test_perf_report.py
	$(MAKE) capture-test
	$(MAKE) overview-test
	$(MAKE) clipboard-test

.PHONY: live-test
live-test: all
	$(CC) $(FLAGS) tests/integration/live.c $(MANAGER_TEST_SOURCES) $(LIBS) -o build/live
	build/live

# Measure the existing processes without rebuilding or relaunching the app.
.PHONY: idle-test
idle-test:
	mkdir -p build
	$(CC) $(FLAGS) tests/performance/idle.c -o build/idle-test
	@worker=$$(pgrep -f '/Orbit --recovery-worker$$'); \
	manager=$$(ps -o ppid= -p "$$worker" | tr -d ' '); \
	build/idle-test "$$manager" "$$worker"

.PHONY: latency
latency:
	mkdir -p build
	$(CC) $(FLAGS) -DLATENCY tests/integration/live.c $(PROFILE_SOURCES) $(LIBS) -o build/latency
	build/latency

.PHONY: scale
scale:
	@mkdir -p build
	@$(CC) $(FLAGS) tests/performance/scale.c $(MODEL_SOURCES) $(LIBS) -o build/scale
	@build/scale

.PHONY: soak-test
soak-test:
	mkdir -p build
	$(CC) $(FLAGS) -Wno-unused-function tests/performance/soak.c $(MODEL_SOURCES) $(LIBS) -o build/soak-test
	build/soak-test

.PHONY: perf-report
perf-report:
	python3 tests/performance/perf_report.py

.PHONY: screenshot-audit
screenshot-audit:
	mkdir -p build
	$(CC) $(FLAGS) tests/screenshots/screenshot_audit.c $(LIBS) -o build/screenshot-audit
	build/screenshot-audit

.PHONY: framework-test lifecycle-test
lifecycle-test: FRAMEWORKS = regular
framework-test lifecycle-test:
	mkdir -p build/frameworks
	$(CC) -dynamiclib -framework AppKit tests/integration/frameworks/accessory.m -o build/frameworks/accessory.dylib
	xcrun swiftc tests/integration/frameworks/fixture.swift -o build/frameworks/native
	$(CC) $(FLAGS) -Wno-unused-function -DLATENCY -DFRAMEWORKS tests/integration/live.c $(PROFILE_SOURCES) $(LIBS) -o build/frameworks/check
	python3 tests/integration/frameworks/run.py $(FRAMEWORKS)

.PHONY: overview-test
overview-test:
	mkdir -p build
	$(CC) $(FLAGS) tests/tiling/overview.c $(MANAGER_TEST_SOURCES) $(LIBS) -o build/overview-test
	build/overview-test

.PHONY: capture-test
capture-test: all
	mkdir -p build
	$(CC) $(FLAGS) -g -fsanitize=address,undefined tests/screenshots/capture.c $(LIBS) -o build/capture-test
	UBSAN_OPTIONS=halt_on_error=1 build/capture-test
	$(CC) $(FLAGS) tests/screenshots/worker.c $(WORKER_TEST_SOURCES) $(LIBS) -o build/worker-test
	build/worker-test --history
	build/worker-test --capture </dev/null


.PHONY: docs-check
docs-check:
	@python3 -B tests/architecture/docs_check.py

CLANG_FORMAT ?= clang-format
CLANG_TIDY ?= clang-tidy
FORMAT_FILES ?= $(SOURCES) $(HEADERS) $(sort $(shell find tests -name '*.c' -o -name '*.h'))

.PHONY: lint format format-check
lint:
	@$(CLANG_TIDY) --quiet $(SOURCES) -- $(FLAGS) -isysroot "$$(xcrun --show-sdk-path)"

format:
	@$(CLANG_FORMAT) --style=file -i $(FORMAT_FILES)

format-check:
	@$(CLANG_FORMAT) --style=file --dry-run --Werror $(FORMAT_FILES)
