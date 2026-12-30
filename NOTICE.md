# Globe · Credits and terms

Globe's code is distributed under the MIT license in LICENSE. The following terms apply to the adapted Earth data and to the game images based on it.

## Earth data

The terrain atlas, shoreline classes and survey layers derive from the project's Copernicus GLO-30 mosaics. They have been resampled and stylized for this game.

produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.

The organisations in charge of the Copernicus programme by law or by delegation do not incur any liability for any use of the Copernicus WorldDEM-30.

Redistribution or communication of these layers is subject to the same obligations in Article 6 of the [Copernicus WorldDEM-30 licence](https://documentation.dataspace.copernicus.eu/APIs/SentinelHub/Data/DEM/resources/license/License-COPDEM-30.pdf). Retain these notices and require subsequent distributors to do the same. This independent game has no official endorsement.

## Artwork

The twelve landscape illustrations in `assets/art/landscapes.png` were created for Globe with OpenAI’s built-in image generation tool. Globe draws the portraits, heraldry, settlement and army symbols, maps and interface from its own code and game data.

## Fonts

Liberation Sans, Charis and DejaVu Sans Mono are distributed with their copyright and license texts in assets/fonts. The files are unmodified. The filenames used by the game identify the roles of the fonts.

## Runtime

Globe uses SDL3, GLM, FreeType, libpng, ZeroMQ and libsodium. Their respective licenses apply.

The Android and iOS builds statically link unmodified [ZeroMQ 4.3.5 source](https://github.com/zeromq/libzmq/releases/download/v4.3.5/zeromq-4.3.5.tar.gz) under MPL 2.0 and [libsodium 1.0.23 source](https://download.libsodium.org/libsodium/releases/libsodium-1.0.23.tar.gz) under the ISC license. The mobile packages include both license texts in the licenses directory.

## Ocean and surface grid

GEBCO Compilation Group (2024), [GEBCO 2024 Grid](https://doi.org/10.5285/1c44ce99-0a0d-5f4f-e063-7086abc0ea0f). The game uses a derived five-arc-minute mean grid. GEBCO combines measured and estimated bathymetry. Resolution and coverage vary. This visualization is for gameplay and must not be used for navigation or safety at sea.

GEBCO, the IHO and the IOC do not endorse this game. The grid is provided as is without a guarantee of accuracy or completeness. See the [GEBCO terms of use](https://www.gebco.net/data-products/gridded-bathymetry/terms-of-use).
