/*
 * Light Kick TV for PS5 - thumbnails and channel pictures.
 * A card asks for a URL; the picture is downloaded and decoded on the worker
 * thread and appears once it is ready. Nothing here is on the drawing thread's
 * critical path. SPDX-License-Identifier: MIT
 */

#pragma once

#include "image.hpp"

#include <string>

namespace imgs
{
// The picture for url, or nullptr while it is still coming (or when it can't
// be decoded: Kick serves some thumbnails as WebP, which this decoder doesn't
// read; the card keeps its placeholder).
[[nodiscard]] const starter::image::Image *get(const std::string &url) noexcept;

// Called every frame on the drawing thread: applies finished downloads and
// lets go of pictures that haven't been drawn for a while.
void update() noexcept;

// Forgets everything (leaving the player, a channel page closing).
void clear() noexcept;

// Forgets the pictures of one screen's worth of scroll: keeps the cache small.
[[nodiscard]] int count() noexcept;
} // namespace imgs
