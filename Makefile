CC = xcrun clang
FLAGS = -std=c17 -D_DARWIN_C_SOURCE -fblocks -Wall -Wextra -Werror -Wno-deprecated-declarations -Isrc -Ivendor -O2
LIBS = -L$(shell xcrun --show-sdk-path)/usr/lib/swift -lsqlite3 -framework Security -framework CoreMedia -framework CoreVideo -framework CoreText -framework ImageIO -framework AVFoundation -framework Speech -framework Cocoa -framework ServiceManagement -framework Carbon -framework ApplicationServices -lobjc
SIGN_IDENTITY ?= Logid-C Dev
OUT = build
APP = $(OUT)/Orbit.app
BIN = $(APP)/Contents/MacOS/Orbit
RESOURCES = resources/Orbit.icns resources/PatrickHand-Regular.ttf resources/PatrickHand-OFL.txt \
            resources/Excalifont-Regular.ttf resources/Excalifont-OFL.txt
SOURCES := $(sort $(shell find src -name '*.c'))
HEADERS := $(sort $(shell find src -name '*.h'))

# The manager fixtures include main.c and windows.c to substitute macOS callbacks.
CONFIG_SOURCES := src/config/config.c src/config/shortcuts.c vendor/toml.c
GEOMETRY_SOURCES := src/tiling/layout/layout_constraints.c src/tiling/tree.c src/tiling/snap_assist.c
MODEL_SOURCES := src/shared/child.c $(GEOMETRY_SOURCES) src/recovery.c $(CONFIG_SOURCES)
MANAGER_TEST_SOURCES := $(filter-out src/main.c src/tiling/windows.c,$(SOURCES)) vendor/toml.c
# Profiling fixtures compile the tree and recovery code under instrumentation.
PROFILE_SOURCES := $(filter-out src/tiling/tree.c src/recovery.c,$(MANAGER_TEST_SOURCES))
WORKER_TEST_SOURCES := $(filter-out src/main.c src/screenshots/capture.c,$(SOURCES)) vendor/toml.c

all: $(BIN)

HISTORY = $(OUT)/history.o
$(HISTORY): src/clipboard/History.swift Makefile
	@mkdir -p "$(OUT)"
	@set -eu; for arch in arm64 x86_64; do \
		xcrun swiftc -parse-as-library -O -target $$arch-apple-macosx14.0 -c $< -o "$(OUT)/history-$$arch.o"; \
	done
	xcrun lipo -create $(OUT)/history-arm64.o $(OUT)/history-x86_64.o -output $@

TRANSCRIBER = $(OUT)/transcriber.o
$(TRANSCRIBER): src/voice/Transcriber.swift Makefile
	@mkdir -p "$(OUT)"
	@set -eu; for arch in arm64 x86_64; do \
		xcrun swiftc -parse-as-library -O -target $$arch-apple-macosx14.0 -c $< -o "$(OUT)/transcriber-$$arch.o"; \
	done
	xcrun lipo -create $(OUT)/transcriber-arm64.o $(OUT)/transcriber-x86_64.o -output $@

$(BIN) release-executable dev-executable clipboard-test clipboard-bench live-test latency framework-test lifecycle-test overview-test prompts-ui-test capture-test: $(HISTORY) $(TRANSCRIBER)

.PHONY: onboarding
onboarding: local-build
	"build/Orbit Local.app/Contents/MacOS/Orbit" --preview-onboarding

$(BIN): $(SOURCES) $(HEADERS) vendor/toml.* Info.plist $(RESOURCES) Makefile
	@mkdir -p "$(dir $(APP))"
	@set -eu; \
	stage=$$(mktemp -d "$(dir $(APP)).orbit.XXXXXX"); \
	trap 'rm -rf "$$stage"' EXIT; \
	app="$$stage/Orbit.app"; \
	mkdir -p "$$app/Contents/MacOS" "$$app/Contents/Resources"; \
	cp Info.plist "$$app/Contents/"; \
	cp $(RESOURCES) "$$app/Contents/Resources/"; \
	$(CC) $(FLAGS) $(SOURCES) $(HISTORY) $(TRANSCRIBER) vendor/toml.c $(LIBS) -o "$$app/Contents/MacOS/Orbit"; \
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
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/crop.c -framework CoreGraphics -o $(OUT)/crop-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/crop-test

.PHONY: text-test
text-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/text_format.c $(LIBS) -o $(OUT)/text-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/text-test

.PHONY: toolbar-test
toolbar-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/toolbar.c -framework CoreGraphics -o $(OUT)/toolbar-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/toolbar-test

.PHONY: readout-test
readout-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/readout.c -framework CoreText -framework CoreFoundation -framework CoreGraphics -o $(OUT)/readout-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/readout-test

.PHONY: export-test
export-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/export.c -framework ImageIO -framework CoreFoundation -framework CoreGraphics -o $(OUT)/export-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/export-test

.PHONY: drawing-test
drawing-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/drawing.c -framework CoreFoundation -framework CoreGraphics -o $(OUT)/drawing-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/drawing-test

.PHONY: scroll-test
scroll-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/screenshots/scroll.c -framework CoreGraphics -o $(OUT)/scroll-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/scroll-test

.PHONY: architecture-test
architecture-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -MM $(SOURCES) > $(OUT)/architecture.d
	@awk -v sources="$(SOURCES)" -v headers="$(HEADERS)" -f tests/architecture/architecture.awk $(OUT)/architecture.d

.PHONY: clipboard-bench
clipboard-bench:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) tests/clipboard/clipboard.c $(MANAGER_TEST_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o $(OUT)/clipboard-bench
	$(OUT)/clipboard-bench --measure

.PHONY: clipboard-test
clipboard-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/clipboard/clipboard.c $(MANAGER_TEST_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o $(OUT)/clipboard-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/clipboard-test

.PHONY: screenshot-unit-test onboarding-test tiling-test recovery-test config-test voice-test prompts-test prompts-ui-test
test: scratchpad-test item-test voice-test prompts-test architecture-test screenshot-unit-test onboarding-test tiling-test recovery-test config-test

prompts-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/prompts/store.c src/prompts/store.c -o $(OUT)/prompts-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/prompts-test

prompts-ui-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/prompts/panel.c $(MANAGER_TEST_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o $(OUT)/prompts-ui-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/prompts-ui-test $(PROMPT_UI_ARGS)

voice-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/voice/waveform.c src/voice/waveform.c -lm -o $(OUT)/voice-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/voice-test

screenshot-unit-test: crop-test text-test toolbar-test readout-test export-test drawing-test scroll-test

onboarding-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/onboarding/practice.c src/onboarding/onboarding.c $(CONFIG_SOURCES) $(LIBS) -o $(OUT)/onboarding-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/onboarding-test

tiling-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/tiling/geometry.c $(GEOMETRY_SOURCES) $(LIBS) -o $(OUT)/geometry-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/geometry-test
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/tiling/model.c $(MODEL_SOURCES) $(LIBS) -o $(OUT)/model-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/model-test

recovery-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) tests/integration/ipc.c src/shared/child.c $(LIBS) -o $(OUT)/ipc-test
	$(OUT)/ipc-test
	ORBIT_WORKER_EXIT=1 $(OUT)/ipc-test

config-test: all
	@set -e; for channel in STABLE LOCAL; do \
		$(CC) $(FLAGS) -DORBIT_$$channel tests/config/migration.c src/app/config_path.c -o $(OUT)/migration-test; \
		$(OUT)/migration-test; \
	done
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/config/reload.c $(CONFIG_SOURCES) $(LIBS) -o $(OUT)/reload-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/reload-test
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
	$(MAKE) workflow-test

.PHONY: live-test
live-test: all
	$(CC) $(FLAGS) tests/integration/live.c $(MANAGER_TEST_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o build/live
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
	$(CC) $(FLAGS) -DLATENCY tests/integration/live.c $(PROFILE_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o build/latency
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
	$(CC) $(FLAGS) -Wno-unused-function -DLATENCY -DFRAMEWORKS tests/integration/live.c $(PROFILE_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o build/frameworks/check
	python3 tests/integration/frameworks/run.py $(FRAMEWORKS)

.PHONY: overview-test
overview-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) tests/tiling/overview.c $(MANAGER_TEST_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o $(OUT)/overview-test
	$(OUT)/overview-test

.PHONY: capture-test
capture-test: all
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -g -fsanitize=address,undefined tests/screenshots/capture.c $(LIBS) -o $(OUT)/capture-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/capture-test
	$(CC) $(FLAGS) tests/screenshots/worker.c $(WORKER_TEST_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o $(OUT)/worker-test
	$(OUT)/worker-test --capture </dev/null


.PHONY: docs-check
docs-check:
	@python3 -B tests/architecture/docs_check.py

CLANG_FORMAT ?= clang-format
CLANG_TIDY ?= clang-tidy
FORMAT_FILES ?= $(SOURCES) $(HEADERS) tests/onboarding/workflow.m $(sort $(shell find tests -name '*.c' -o -name '*.h'))

.PHONY: lint format format-check
lint:
	@$(CLANG_TIDY) --quiet $(SOURCES) -- $(FLAGS) -isysroot "$$(xcrun --show-sdk-path)"

format:
	@$(CLANG_FORMAT) --style=file -i $(FORMAT_FILES)

format-check:
	@$(CLANG_FORMAT) --style=file --dry-run --Werror $(FORMAT_FILES)

.PHONY: scratchpad-test
scratchpad-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/scratchpad/note.c src/scratchpad/scratch_note.c $(LIBS) -o $(OUT)/scratchpad-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/scratchpad-test
	$(CC) $(FLAGS) -DORBIT_LOCAL -fsanitize=address,undefined tests/scratchpad/note.c src/scratchpad/scratch_note.c $(LIBS) -o $(OUT)/scratchpad-local-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/scratchpad-local-test

.PHONY: item-test coverage
item-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) -fsanitize=address,undefined tests/clipboard/item.c src/clipboard/item.c $(LIBS) -o $(OUT)/item-test
	UBSAN_OPTIONS=halt_on_error=1 $(OUT)/item-test

coverage: SUITE = test
coverage-full: SUITE = verify
.PHONY: coverage-full
coverage coverage-full:
	@mkdir -p build/$@
	@rm -rf build/$@/bin build/$@/raw build/$@/html build/$@/totals.json
	@mkdir -p build/$@/raw
	LLVM_PROFILE_FILE="$(CURDIR)/build/$@/raw/%p-%m.profraw" $(MAKE) $(SUITE) OUT=build/$@/bin FLAGS="$(FLAGS) -O0 -fprofile-instr-generate -fcoverage-mapping"
	xcrun llvm-profdata merge -sparse -failure-mode=any build/$@/raw/*.profraw -o build/$@/run.profdata
	python3 -B tests/architecture/coverage_report.py build/$@

.PHONY: visual-test workflow-test resource-test check
visual-test: workflow-test
workflow-test:
	mkdir -p $(OUT)
	$(CC) $(FLAGS) tests/onboarding/workflow.m src/onboarding/onboarding.c $(CONFIG_SOURCES) $(LIBS) -o $(OUT)/workflow-test
	$(OUT)/workflow-test

resource-test:
	@rm -f build/resource.json
	ORBIT_SOAK_SEED=418 ORBIT_SOAK_DURATION=5 ORBIT_SOAK_OUT=build/resource.json $(MAKE) soak-test
	python3 -B tests/performance/resource_check.py build/resource.json

check: docs-check format-check lint guard-test coverage resource-test

.PHONY: guard-test
guard-test:
	cd tests && python3 -B -m architecture.test_quality

# Release app staging is isolated from the developer bundle and test fixtures.
.PHONY: release package release-executable
export VERSION SIGN_IDENTITY
release package:
	python3 scripts/release.py $@

release-executable:
	$(CC) $(FLAGS) -DORBIT_RELEASE -arch arm64 -arch x86_64 -mmacosx-version-min=14.0 \
		$(SOURCES) $(HISTORY) $(TRANSCRIBER) vendor/toml.c $(LIBS) -F"$(SPARKLE)" -framework Sparkle \
		-Wl,-rpath,@executable_path/../Frameworks -o "$(APP_BINARY)"

.PHONY: dev dev-executable local-build watch stop restart reset-local
dev restart watch stop reset-local:
	python3 scripts/local.py $@

local-build:
	python3 scripts/release.py local

dev-executable:
	$(CC) $(FLAGS) -DORBIT_LOCAL $(SOURCES) $(HISTORY) $(TRANSCRIBER) vendor/toml.c $(LIBS) -o "$(APP_BINARY)"

.PHONY: history-test history-bench
$(OUT)/history-tests: src/clipboard/History.swift tests/clipboard/HistoryTests.swift Makefile
	@mkdir -p "$(OUT)"
	xcrun swiftc -parse-as-library -O $(filter %.swift,$^) -o $@

history-test: $(OUT)/history-tests $(OUT)/history-bridge
	$(OUT)/history-tests
	@set -eu; dir=$$(mktemp -d "$(OUT)/fixture.XXXXXX"); $(OUT)/history-bridge "$$dir"; rmdir "$$dir"

history-bench: $(OUT)/history-tests
	$(OUT)/history-tests --measure

$(OUT)/history-bridge: src/clipboard/History.swift tests/clipboard/history_bridge.c src/clipboard/item.c $(HEADERS) Makefile
	@mkdir -p "$(OUT)"
	xcrun swiftc -parse-as-library -target $$(uname -m)-apple-macosx14.0 -D HISTORY_FIXTURE -c $< -o $(OUT)/history-fixture.o
	$(CC) $(FLAGS) tests/clipboard/history_bridge.c src/clipboard/item.c $(OUT)/history-fixture.o $(LIBS) -o $@

.PHONY: expander-bench
expander-bench:
	@mkdir -p $(OUT)
	$(CC) $(FLAGS) tests/prompts/trigger_bench.c -o $(OUT)/trigger-bench
	@set -e; for n in 0 100 1000 10000 100000; do $(OUT)/trigger-bench $$n; done

.PHONY: expander-profile
expander-profile: $(HISTORY) $(TRANSCRIBER)
	$(CC) $(FLAGS) tests/prompts/panel.c $(MANAGER_TEST_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o $(OUT)/expander-profile
	$(OUT)/expander-profile --idle

.PHONY: tasks-test
tasks-test: $(HISTORY) $(TRANSCRIBER)
	@mkdir -p $(OUT)/tasks-review
	$(CC) $(FLAGS) -DORBIT_LOCAL tests/tasks/panel.c $(MANAGER_TEST_SOURCES) $(HISTORY) $(TRANSCRIBER) $(LIBS) -o $(OUT)/tasks-test
	$(OUT)/tasks-test
