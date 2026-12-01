/* Copyright Vital Audio, LLC
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

#pragma once

#include <cstdio>

#include "graphics_utils.h"
#include "post_effects.h"
#include "shapes.h"
#include "space.h"

#include <algorithm>
#include <numeric>

namespace gmpi::gpu {
  class Shader;

  inline ClampBounds clampToRect(const ClampBounds& clamp, const IBounds& rect, int x, int y) {
    return clamp.clamp(static_cast<float>(rect.x() - x), static_cast<float>(rect.y() - y),
                       static_cast<float>(rect.width()), static_cast<float>(rect.height()));
  }

  inline int numShapePieces(const BaseShape& shape, int x, int y, const std::vector<IBounds>& invalid_rects) {
    auto check_overlap = [x, y, &shape](IBounds invalid_rect) {
      ClampBounds clamp = clampToRect(shape.clamp, invalid_rect, x, y);
      return !shape.totallyClamped(clamp);
    };
    return static_cast<int>(std::count_if(invalid_rects.begin(), invalid_rects.end(), check_overlap));
  }

  template<typename T>
  int numShapes(const BatchVector<T>& batches) {
    int total_size = 0;
    for (const auto& batch : batches) {
      auto count_pieces = [&batch](int sum, const T& shape) {
        return sum + numShapePieces(shape, batch.x, batch.y, *batch.invalid_rects);
      };
      total_size += std::accumulate(batch.shapes->begin(), batch.shapes->end(), 0, count_pieces);
    }
    return total_size;
  }

  void setUniformDimensions(int width, int height);
  void setOriginFlipUniform(bool origin_flip);
  void setBlendMode(BlendMode draw_state);

  bool initTransientQuadBuffers(int num_quads, const gfx::VertexLayout& layout,
                                gfx::TransientVertexBuffer* vertex_buffer,
                                gfx::TransientIndexBuffer* index_buffer);
  uint8_t* initQuadVerticesWithLayout(int num_quads, const gfx::VertexLayout& layout);
  template<typename T>
  T* initQuadVertices(int num_quads) {
    return reinterpret_cast<T*>(initQuadVerticesWithLayout(num_quads, T::layout()));
  }

  void submitShapes(const Layer& layer, const EmbeddedFile& vertex_shader,
                    const EmbeddedFile& fragment_shader, bool radial_gradient, int submit_pass);

  void setImageAtlasUniform(const BatchVector<ImageWrapper>& batches);
  void setPathDataUniform(const BatchVector<PathFillWrapper>& batches);

  void setClipMaskUniforms(const ClipMask* clip, BlendMode blend);
  void submitShader(const BatchVector<ShaderWrapper>& batches, const Layer& layer, int submit_pass);
  void submitShadedPathFills(const BatchVector<PathFillWrapper>& batches, const Layer& layer, int submit_pass);
  void submitSampleRegions(const BatchVector<SampleRegion>& batches, const Layer& layer, int submit_pass);

  template<typename V>
  struct QuadVertices {
    V* vertices = nullptr;
    int num_shapes = 0;
    bool radial_gradient = false;
  };

  template<typename T>
  QuadVertices<typename T::Vertex> setupQuads(const BatchVector<T>& batches) {
    QuadVertices<typename T::Vertex> results;
    results.num_shapes = numShapes(batches);
    if (results.num_shapes == 0)
      return results;

    results.vertices = initQuadVertices<typename T::Vertex>(results.num_shapes);
    if (results.vertices == nullptr)
      return results;
    int vertex_index = 0;

    for (const auto& batch : batches) {
      for (const T& shape : *batch.shapes) {
        for (const IBounds& invalid_rect : *batch.invalid_rects) {
          ClampBounds clamp = clampToRect(shape.clamp, invalid_rect, batch.x, batch.y);
          if (shape.totallyClamped(clamp))
            continue;

          clamp = clamp.withOffset(batch.x, batch.y);
          setQuadPositions(results.vertices + vertex_index, shape, clamp, static_cast<float>(batch.x),
                           static_cast<float>(batch.y));
          shape.setVertexData(results.vertices + vertex_index);
          results.radial_gradient = shape.radialGradient();
          vertex_index += kVerticesPerQuad;
        }
      }
    }

    GMPI_GPU_ASSERT(vertex_index == results.num_shapes * kVerticesPerQuad);
    return results;
  }

  template<typename T>
  static void submitBaseShapes(const BatchVector<T>& batches, BlendMode state, Layer& layer, int submit_pass) {
    auto quads = setupQuads(batches);
    if (quads.vertices == nullptr)
      return;

    setBlendMode(state);
    submitShapes(layer, T::vertexShader(), T::fragmentShader(), quads.radial_gradient, submit_pass);
  }

  template<typename T>
  static void submitShapes(const BatchVector<T>& batches, BlendMode state, Layer& layer, int submit_pass) {
    submitBaseShapes(batches, state, layer, submit_pass);
  }

  template<>
  inline void submitShapes<PathFillWrapper>(const BatchVector<PathFillWrapper>& batches,
                                            BlendMode state, Layer& layer, int submit_pass) {
    // An atlas that overflowed has no frame buffer; binding its texture
    // handle (garbage) crashed the driver. Drop the batch, loudly.
    if (!batches.empty() && !batches[0].shapes->empty()) {
      PathAtlas* atlas = batches[0].shapes->front().path_atlas;
      if (atlas && !atlas->hasFrameBuffer()) {
        GMPI_GPU_LOG("Path atlas has no frame buffer (overflowed?): skipping path batch");
        static bool warned = false;
        if (!warned) {
          warned = true;
          fprintf(stderr, "[gmpi::gpu] path atlas has no frame buffer (overflowed): path fills skipped\n");
        }
        return;
      }
    }
    setBlendMode(state);
    setPathDataUniform(batches);
    // A shader brush's path fill: same coverage quad, its own program.
    if (!batches.empty() && !batches[0].shapes->empty() && batches[0].shapes->front().shader) {
      submitShadedPathFills(batches, layer, submit_pass);
      return;
    }
    submitBaseShapes(batches, state, layer, submit_pass);
  }

  template<>
  inline void submitShapes<ImageWrapper>(const BatchVector<ImageWrapper>& batches, BlendMode state,
                                         Layer& layer, int submit_pass) {
    setBlendMode(state);
    setImageAtlasUniform(batches);
    submitBaseShapes(batches, state, layer, submit_pass);
  }




  template<>
  inline void submitShapes<ShaderWrapper>(const BatchVector<ShaderWrapper>& batches,
                                          BlendMode state, Layer& layer, int submit_pass) {
    setBlendMode(state);
    submitShader(batches, layer, submit_pass);
  }


  template<>
  inline void submitShapes<SampleRegion>(const BatchVector<SampleRegion>& batches, BlendMode state,
                                         Layer& layer, int submit_pass) {
    PostEffect* post_effect = batches[0].shapes->front().post_effect;

    if (post_effect)
      post_effect->submit(batches, layer, submit_pass);
    else {
      setBlendMode(state);
      submitSampleRegions(batches, layer, submit_pass);
    }
  }

  class SubmitBatch;

  struct PositionedBatch {
    SubmitBatch* batch = nullptr;
    std::vector<IBounds>* invalid_rects {};
    int x = 0;
    int y = 0;
  };

  class SubmitBatch {
  public:
    explicit SubmitBatch(BlendMode blend_mode) : blend_mode_(blend_mode) { }
    virtual ~SubmitBatch() = default;
    virtual void clear() = 0;
    virtual void submit(Layer& layer, int submit_pass, const std::vector<PositionedBatch>& others) = 0;

    bool overlapsShape(const BaseShape& shape) const {
      int x = static_cast<int>(shape.x);
      int y = static_cast<int>(shape.y);
      int right = static_cast<int>(shape.x + shape.width);
      int bottom = static_cast<int>(shape.y + shape.height);
      return std::any_of(areas_.begin(), areas_.end(), [x, y, right, bottom](auto& area) {
        return x < area.right && right > area.x && y < area.bottom && bottom > area.y;
      });
    }

    const void* id() const { return id_; }
    const ClipMask* clip() const { return clip_; }
    bool match(const void* id, BlendMode blend_mode, bool radial_gradient, const ClipMask* clip) const {
      return id_ == id && blend_mode_ == blend_mode && radial_gradient_ == radial_gradient && clip_ == clip;
    }
    bool match(const SubmitBatch* other) const { return compare(other) == 0; }

    void setBlendMode(BlendMode blend_mode) { blend_mode_ = blend_mode; }
    BlendMode blendMode() const { return blend_mode_; }
    bool radialGradient() const { return radial_gradient_; }

    int compare(const SubmitBatch* other) const {
      if (other == nullptr)
        return 1;

      if (id_ < other->id_)
        return -1;
      if (id_ > other->id_)
        return 1;
      if (blend_mode_ < other->blend_mode_)
        return -1;
      if (blend_mode_ > other->blend_mode_)
        return 1;
      if (radial_gradient_ < other->radial_gradient_)
        return -1;
      if (radial_gradient_ > other->radial_gradient_)
        return 1;
      if (clip_ < other->clip_)
        return -1;
      if (clip_ > other->clip_)
        return 1;
      return 0;
    }

    void clearAreas() { areas_.clear(); }
    void addShapeArea(const BaseShape& shape) {
      GMPI_GPU_ASSERT(id_ == nullptr || id_ == shape.batch_id);
      GMPI_GPU_ASSERT(areas_.empty() || clip_ == shape.clip);
      id_ = shape.batch_id;
      clip_ = shape.clip;
      radial_gradient_ = shape.radialGradient();
      areas_.push_back({ shape.x, shape.y, shape.x + shape.width, shape.y + shape.height });
    }

  private:
    struct Area {
      float x, y, right, bottom;
    };

    const void* id_ = nullptr;
    const ClipMask* clip_ = nullptr;
    std::vector<Area> areas_;
    BlendMode blend_mode_;
    bool radial_gradient_ = false;
  };

  template<typename T>
  class ShapeBatch : public SubmitBatch {
  public:
    explicit ShapeBatch(BlendMode blend_mode) : SubmitBatch(blend_mode) { }
    ~ShapeBatch() override = default;

    void clear() override {
      clearAreas();
      shapes_.clear();
    }

    void submit(Layer& layer, int submit_pass, const std::vector<PositionedBatch>& batches) override {
      BatchVector<T> batch_list;
      batch_list.reserve(batches.size());
      for (const PositionedBatch& batch : batches) {
        GMPI_GPU_ASSERT(batch.batch->id() == id());
        const std::vector<T>* shapes = &reinterpret_cast<ShapeBatch<T>*>(batch.batch)->shapes_;
        batch_list.emplace_back(shapes, batch.invalid_rects, batch.x, batch.y);
      }
      // The mask is looked up by frame-buffer pixel, so it assumes the shapes
      // are drawn at their own position (every region the adaptor uses is).
      GMPI_GPU_ASSERT(!clip() || std::all_of(batches.begin(), batches.end(), [](auto& b) { return b.x == 0 && b.y == 0; }));
      setClipMaskUniforms(clip(), blendMode());
      submitShapes(batch_list, blendMode(), layer, submit_pass);
    }

    void addShape(T shape) {
      addShapeArea(shape);
      shapes_.push_back(std::move(shape));
    }

  private:
    std::vector<T> shapes_;
  };

  class ShapeBatcher {
  public:
    void clear() {
      for (auto& batch : batches_) {
        batch->clear();
        unused_batches_[batch->id()].push_back(std::move(batch));
      }
      batches_.clear();
    }

    void submit(Layer& layer, int submit_pass) {
      for (auto& batch : batches_)
        batch->submit(layer, submit_pass, {});
    }

    int autoBatchIndex(const BaseShape& shape, BlendMode blend) const {
      int num_batches = static_cast<int>(batches_.size());
      int match = num_batches;
      int insert = num_batches;
      for (int i = num_batches - 1; i >= 0; --i) {
        SubmitBatch* batch = batches_[i].get();
        if (batch->match(shape.batch_id, blend, shape.radialGradient(), shape.clip))
          match = i;
        if (batch->overlapsShape(shape))
          break;
        if (batch->id() > shape.batch_id)
          insert = i;
      }
      if (match < batches_.size())
        return match;
      return insert;
    }

    int manualBatchIndex(const BaseShape& shape) const {
      if (batches_.empty())
        return 0;

      return static_cast<int>(batches_.size()) - 1;
    }

    int batchIndex(const BaseShape& shape, BlendMode blend) const {
      if (manual_batching_)
        return manualBatchIndex(shape);
      return autoBatchIndex(shape, blend);
    }

    template<typename T>
    ShapeBatch<T>* createNewBatch(const void* id, BlendMode blend, int insert_index) {
      if (!unused_batches_[id].empty()) {
        auto batch = std::move(unused_batches_[id].back());
        unused_batches_[id].pop_back();
        batch->setBlendMode(blend);
        batches_.insert(batches_.begin() + insert_index, std::move(batch));
      }
      else
        batches_.insert(batches_.begin() + insert_index, std::make_unique<ShapeBatch<T>>(blend));

      return reinterpret_cast<ShapeBatch<T>*>(batches_[insert_index].get());
    }

    template<typename T>
    void addShape(T shape, BlendMode blend = BlendMode::Alpha) {
      int batch_index = batchIndex(shape, blend);
      bool match = batch_index < batches_.size() &&
                   batches_[batch_index]->match(shape.batch_id, blend, shape.radialGradient(), shape.clip);
      ShapeBatch<T>* batch = match ? reinterpret_cast<ShapeBatch<T>*>(batches_[batch_index].get()) :
                                     createNewBatch<T>(shape.batch_id, blend, batch_index);

      batch->addShape(std::move(shape));
    }

    void setManualBatching(bool manual) { manual_batching_ = manual; }

    int numBatches() const { return static_cast<int>(batches_.size()); }
    bool isEmpty() const { return batches_.empty(); }
    SubmitBatch* batchAtIndex(int index) const { return batches_[index].get(); }

  private:
    std::vector<std::unique_ptr<SubmitBatch>> batches_;
    std::map<const void*, std::vector<std::unique_ptr<SubmitBatch>>> unused_batches_;
    bool manual_batching_ = false;
  };
}