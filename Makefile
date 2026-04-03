CXX  := g++

.PHONY: clean 3rdparty

dapp: dapp.cpp
	make -C 3rdparty
	$(CXX) -std=c++20 -O3 -o $@ $^ -lcrypto 


clean:
	@rm -rf dapp
	make -C 3rdparty clean
