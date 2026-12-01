# Compile the C++ application to browser-targeted WebAssembly.
FROM emscripten/emsdk:latest AS build
WORKDIR /source
COPY . .
RUN emcmake cmake -S . -B build/wasm -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    && cmake --build build/wasm --parallel 2

# Serve the generated HTML, JavaScript and Wasm using a Debian-based image.
FROM nginx:stable-bookworm
COPY nginx.conf /etc/nginx/conf.d/default.conf
COPY --from=build /source/build/wasm/web/ /usr/share/nginx/html/
EXPOSE 12333
