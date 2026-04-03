
# syntax=docker.io/docker/dockerfile:1
FROM --platform=linux/riscv64 ubuntu:22.04 AS builder

ARG DEBIAN_FRONTEND=noninteractive
RUN <<EOF
set -e
apt-get update
apt-get install -y --no-install-recommends \
  autoconf \
  automake \
  build-essential \
  ca-certificates \
  curl \
  libtool \
  libssl-dev \
  wget
rm -rf /var/lib/apt/lists/*
EOF


WORKDIR /opt/cartesi/dapp
COPY . .
RUN make

FROM --platform=linux/riscv64 ubuntu:22.04

ARG MACHINE_EMULATOR_TOOLS_VERSION=0.14.1
ADD https://github.com/cartesi/machine-emulator-tools/releases/download/v${MACHINE_EMULATOR_TOOLS_VERSION}/machine-emulator-tools-v${MACHINE_EMULATOR_TOOLS_VERSION}.deb /
RUN dpkg -i /machine-emulator-tools-v${MACHINE_EMULATOR_TOOLS_VERSION}.deb \
  && rm /machine-emulator-tools-v${MACHINE_EMULATOR_TOOLS_VERSION}.deb

LABEL io.cartesi.rollups.sdk_version=0.9.0
LABEL io.cartesi.rollups.ram_size=512Mi

ARG DEBIAN_FRONTEND=noninteractive
RUN <<EOF
set -e
apt-get update
apt-get install -y --no-install-recommends \
  busybox-static=1:1.30.1-7ubuntu3
rm -rf /var/lib/apt/lists/* /var/log/* /var/cache/*
useradd --create-home --user-group dapp
EOF

ENV PATH="/opt/cartesi/bin:${PATH}"

WORKDIR /opt/cartesi/dapp
COPY rf_model.bin .
RUN chmod 777 rf_model.bin
RUN mkdir ./Datasets
RUN mkdir ./Datasets/Purchase ./Datasets/Adult ./Datasets/Heart ./Datasets/Routes ./Datasets/Bike ./Datasets/Bank ./Vaccine

COPY ./Datasets/Bike/train.txt ./Datasets/Bike/test.txt ./Datasets/Bike/
COPY ./Datasets/Vaccine/test.txt ./Datasets/Vaccine/train.txt ./Datasets/Vaccine/
COPY ./Datasets/Purchase/test.txt ./Datasets/Purchase/train.txt ./Datasets/Purchase/
COPY ./Datasets/Heart/train.txt ./Datasets/Heart/
COPY ./Datasets/Heart/test.txt  ./Datasets/Heart/
COPY ./Datasets/Route/train.txt ./Datasets/Routes/
COPY ./Datasets/Route/test.txt ./Datasets/Routes/
COPY ./Datasets/train.txt ./Datasets/Adult/
COPY ./Datasets/test.txt ./Datasets/Adult/
COPY ./Datasets/Bank/train.txt ./Datasets/Bank
COPY ./Datasets/Bank/test.txt ./Datasets/Bank

#COPY Datasets/* ./Datasets/
COPY DynFrs.h .
COPY picojson.h .
COPY roc_auc.h .
COPY input.json .
COPY --from=builder /opt/cartesi/dapp/dapp .
COPY removed_users.txt .


ENV ROLLUP_HTTP_SERVER_URL="http://127.0.0.1:5004"

ENTRYPOINT ["rollup-init"]

CMD ["/opt/cartesi/dapp/dapp < input.json"]
#CMD ["/opt/cartesi/dapp/dapp -data Adult -auto -unl_cnt 100 -acc"]
#CMD ["/opt/cartesi/dapp/dapp -data Adult -T 100 -k 10 -d 30 -s 20 -stream 500000 500000 1000000"]
