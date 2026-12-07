FROM node:20-bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends g++ && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY cpp ./cpp
RUN g++ -std=c++14 -O2 -Wall -Wextra -I./cpp/include \
    ./cpp/src/CommitList.cpp \
    ./cpp/src/HashUtil.cpp \
    ./cpp/src/FileSystemUtil.cpp \
    ./cpp/src/Repository.cpp \
    ./cpp/src/main.cpp \
    -o ./vcs

COPY server/package*.json ./server/
RUN cd server && npm install --omit=dev

COPY server ./server
COPY public ./public

ENV PORT=7860
ENV VCS_BIN=/app/vcs
EXPOSE 7860

CMD ["node", "server/server.js"]
