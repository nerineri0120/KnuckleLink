# KnuckleLink 専用サーバーの Docker イメージ
#
#   ビルド:  docker build -t knucklelink-server .
#   起動:    docker run -d --name knuckle -p 50000:50000/udp knucklelink-server
#   ログ:    docker logs -f knuckle
#   停止:    docker stop knuckle
#
# 1段目でビルドし、2段目には実行ファイルだけを入れる（イメージが小さくなる）

#--- 1段目：ビルド --------------------------------------------------------------
FROM ubuntu:24.04 AS build
RUN apt-get update \
 && apt-get install -y --no-install-recommends g++ cmake make \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt .
COPY Shared Shared
COPY Server Server
COPY Tests Tests
RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
 && cmake --build build -j \
 && ./build/KnuckleLinkTests Determinism

#--- 2段目：実行 ----------------------------------------------------------------
FROM ubuntu:24.04
RUN useradd --system --no-create-home --shell /usr/sbin/nologin knuckle
COPY --from=build /src/build/KnuckleLinkServer /usr/local/bin/KnuckleLinkServer
USER knuckle
EXPOSE 50000/udp
ENTRYPOINT ["KnuckleLinkServer"]
# Docker のネットワークではLANへのブロードキャストが届かないので、検索用の知らせは切っておく
CMD ["--port", "50000", "--no-beacon", "--name", "DOCKER SERVER"]
