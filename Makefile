# Atajos. Los tests corren en la PC, sin la placa.
.PHONY: test test-cpp test-py build upload-monitor upload-spray monitor

test: test-cpp test-py

test-cpp:
	mkdir -p .pio
	g++ -std=c++17 -Wall -Wextra -Werror -Ilib/common/src tests/host/test_filters.cpp -o .pio/test_filters
	./.pio/test_filters
	g++ -std=c++17 -Wall -Wextra -Werror -Ifirmware/monitor tests/host/test_agro.cpp firmware/monitor/agro.cpp -o .pio/test_agro
	./.pio/test_agro
	g++ -std=c++17 -Wall -Wextra -Werror -Wno-format-truncation -Ilib/common/src tests/host/test_lcd.cpp -o .pio/test_lcd
	./.pio/test_lcd

test-py:
	python3 -m unittest discover -s tests -v

build:
	pio run -e monitor -e spray

upload-monitor:
	pio run -e monitor -t upload -t monitor

upload-spray:
	pio run -e spray -t upload -t monitor

monitor:
	pio device monitor
