FROM ubuntu:24.04
# SDL and Vulkan discover graphics and audio backends dynamically.
RUN apt-get update && apt-get install -y --no-install-recommends \
    libdbus-1-3 libdecor-0-plugin-1-cairo libdrm2 libegl1 libgbm1 libgl1 libgl1-mesa-dri \
    libgles2 libpulse0 libudev1 libvulkan1 libwayland-client0 libwayland-cursor0 \
    libwayland-egl1 libx11-6 libxcursor1 libxext6 libxfixes3 libxi6 libxkbcommon0 \
    libxrandr2 libxss1 libxtst6 mesa-vulkan-drivers && apt-get clean && \
    install -d -o 1000 -g 1000 -m 0700 /data
WORKDIR /opt/globe
COPY . ./
ENV HOME=/data XDG_DATA_HOME=/data
USER 1000:1000
EXPOSE 38765/tcp
ENTRYPOINT ["/opt/globe/Globe"]
