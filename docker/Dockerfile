# Build env for dannephoto/magiclantern_hg_02: needs python2, make <= 4.2, gcc < 10 (-fcommon default)
FROM ubuntu:20.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        make gcc libc6-dev gcc-arm-none-eabi libnewlib-arm-none-eabi \
        python2 python3 python3-docutils zip \
    && ln -sf /usr/bin/python2 /usr/bin/python \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /ml
