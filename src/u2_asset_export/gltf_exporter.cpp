#include "u2_asset_export/gltf_exporter.h"
#include "u2_asset_export/texture_exporter.h"
#include "ndlib/io/package_manager.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string json_escape(const std::string &s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\b') out += "\\b";
        else if (c == '\f') out += "\\f";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\u%04x", c);
            out += buf;
        } else {
            out.push_back(char(c));
        }
    }
    return out;
}

void write_le32_vec(std::vector<uint8_t> &dst, uint32_t v) {
    dst.push_back(uint8_t(v & 0xFF));
    dst.push_back(uint8_t((v >> 8) & 0xFF));
    dst.push_back(uint8_t((v >> 16) & 0xFF));
    dst.push_back(uint8_t((v >> 24) & 0xFF));
}

float finite_f(float v, float fallback = 0.f) {
    return std::isfinite(v) ? v : fallback;
}

std::array<float, 4> safe_quat(const std::array<float, 4> &q) {
    for (float c : q) if (!std::isfinite(c)) return {0.f, 0.f, 0.f, 1.f};
    const float n = std::sqrt(q[0]*q[0] + q[1]*q[1] + q[2]*q[2] + q[3]*q[3]);
    if (!std::isfinite(n) || n <= 1e-8f) return {0.f, 0.f, 0.f, 1.f};
    return {q[0]/n, q[1]/n, q[2]/n, q[3]/n};
}

void pad_align4(std::vector<uint8_t> &buf, uint8_t pad_byte) {
    while ((buf.size() & 3u) != 0) buf.push_back(pad_byte);
}

template <typename T>
size_t append_bin(std::vector<uint8_t> &bin, const T *data, size_t count) {
    pad_align4(bin, 0);
    const size_t offset = bin.size();
    const size_t bytes = count * sizeof(T);
    if (bytes && data) {
        const auto *raw = reinterpret_cast<const uint8_t *>(data);
        bin.insert(bin.end(), raw, raw + bytes);
    }
    return offset;
}

struct BufferViewDesc {
    size_t offset{0};
    size_t length{0};
    int target{0}; // 34962 ARRAY_BUFFER, 34963 ELEMENT_ARRAY_BUFFER, 0 none
};

struct AccessorDesc {
    size_t buffer_view{0};
    size_t count{0};
    int component_type{5126}; // 5126 FLOAT, 5125 UNSIGNED_INT, 5121 UNSIGNED_BYTE
    std::string type;
    bool has_min_max{false};
    std::array<float, 3> min_v{};
    std::array<float, 3> max_v{};
};

bool write_binary_file(const std::filesystem::path &path, const uint8_t *data, size_t size) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream fp(path, std::ios::binary | std::ios::trunc);
    if (!fp) return false;
    fp.write(reinterpret_cast<const char *>(data), std::streamsize(size));
    return fp.good();
}

bool write_text_file(const std::filesystem::path &path, const std::string &text) {
    return write_binary_file(path, reinterpret_cast<const uint8_t *>(text.data()), text.size());
}

bool is_albedo_param(const std::string &p) {
    return p.find("Color") != std::string::npos || p.find("color") != std::string::npos ||
           p.find("Diffuse") != std::string::npos || p.find("diffuse") != std::string::npos ||
           p.find("Albedo") != std::string::npos;
}

bool is_normal_param(const std::string &p) {
    return p.find("Normal") != std::string::npos || p.find("normal") != std::string::npos ||
           p.find("Bump") != std::string::npos;
}

} // namespace

bool u2_export_WriteGlb(const std::filesystem::path &out_path,
                        const std::vector<U2NativeMeshPreview> &meshes,
                        const U2NativeJointHierarchyPreview *skeleton,
                        const U2NativeAnimClipPreview *anim,
                        const std::vector<U2NativeTexturePreview> *textures) {
    if (meshes.empty()) return false;
    try {
        std::vector<uint8_t> bin;
        std::vector<BufferViewDesc> views;
        std::vector<AccessorDesc> accessors;

        struct EmbeddedImg { size_t view_idx{0}; };
        std::vector<EmbeddedImg> images;
        std::map<int32_t, size_t> tex_to_gltf_img;

        auto ensure_image = [&](int32_t img_idx) -> int {
            if (!textures || img_idx < 0 || size_t(img_idx) >= textures->size()) return -1;
            auto it = tex_to_gltf_img.find(img_idx);
            if (it != tex_to_gltf_img.end()) return int(it->second);
            const auto &t = (*textures)[size_t(img_idx)];
            const U2NativeTexturePixels *px = nullptr;
            if (!t.mipmaps.empty() && !t.mipmaps[0].rgba.empty()) px = &t.mipmaps[0];
            else if (!t.pixels.rgba.empty()) px = &t.pixels;
            if (!px) return -1;
            std::vector<uint8_t> png;
            if (!u2_export_EncodePngRgba(*px, &png) || png.empty()) return -1;
            const size_t off = append_bin(bin, png.data(), png.size());
            const size_t v_idx = views.size();
            views.push_back({off, png.size(), 0});
            const size_t i_idx = images.size();
            images.push_back({v_idx});
            tex_to_gltf_img[img_idx] = i_idx;
            return int(i_idx);
        };

        struct MaterialDesc {
            std::string name;
            int base_color_tex{-1};
            int normal_tex{-1};
        };
        std::vector<MaterialDesc> materials;

        struct PrimDesc {
            int pos_acc{-1};
            int norm_acc{-1};
            int uv_acc{-1};
            int joints_acc{-1};
            int weights_acc{-1};
            int idx_acc{-1};
            int mat_idx{-1};
        };
        struct MeshNodeDesc {
            std::string name;
            PrimDesc prim;
        };
        std::vector<MeshNodeDesc> mesh_nodes;

        const bool has_skin = skeleton && !skeleton->joints.empty() && skeleton->joints.size() <= 255;

        for (size_t mi = 0; mi < meshes.size(); ++mi) {
            const auto &m = meshes[mi];
            if (m.positions.empty() || m.triangles.empty()) continue;

            PrimDesc prim;
            // POSITION
            std::array<float, 3> pmin{1e30f, 1e30f, 1e30f}, pmax{-1e30f, -1e30f, -1e30f};
            for (const auto &p : m.positions) {
                for (size_t c = 0; c < 3; ++c) {
                    const float v = std::isfinite(p[c]) ? p[c] : 0.f;
                    pmin[c] = std::min(pmin[c], v);
                    pmax[c] = std::max(pmax[c], v);
                }
            }
            {
                const size_t off = append_bin(bin, m.positions.data(), m.positions.size());
                const size_t v_idx = views.size();
                views.push_back({off, m.positions.size() * 12, 34962});
                prim.pos_acc = int(accessors.size());
                accessors.push_back({v_idx, m.positions.size(), 5126, "VEC3", true, pmin, pmax});
            }

            // NORMAL
            if (m.normals.size() == m.positions.size()) {
                std::vector<std::array<float, 3>> norms(m.normals.size());
                for (size_t i = 0; i < m.normals.size(); ++i) {
                    const float x = m.normals[i][0], y = m.normals[i][1], z = m.normals[i][2];
                    const float len = std::hypot(x, std::hypot(y, z));
                    if (std::isfinite(len) && len > 1e-6f) norms[i] = {x / len, y / len, z / len};
                    else norms[i] = {0.f, 1.f, 0.f};
                }
                const size_t off = append_bin(bin, norms.data(), norms.size());
                const size_t v_idx = views.size();
                views.push_back({off, norms.size() * 12, 34962});
                prim.norm_acc = int(accessors.size());
                accessors.push_back({v_idx, norms.size(), 5126, "VEC3", false, {}, {}});
            }

            // TEXCOORD_0
            if (m.texcoords.size() == m.positions.size()) {
                const size_t off = append_bin(bin, m.texcoords.data(), m.texcoords.size());
                const size_t v_idx = views.size();
                views.push_back({off, m.texcoords.size() * 8, 34962});
                prim.uv_acc = int(accessors.size());
                accessors.push_back({v_idx, m.texcoords.size(), 5126, "VEC2", false, {}, {}});
            }

            // JOINTS_0 + WEIGHTS_0
            if (has_skin && m.global_skin_indices.size() == m.positions.size() &&
                m.skin_weights.size() == m.positions.size()) {
                std::vector<std::array<uint8_t, 4>> jnts(m.positions.size());
                std::vector<std::array<float, 4>> wgts = m.skin_weights;
                for (size_t v = 0; v < m.positions.size(); ++v) {
                    for (size_t k = 0; k < 4; ++k) {
                        const uint8_t ji = m.global_skin_indices[v][k];
                        if (wgts[v][k] <= 0.f || ji >= skeleton->joints.size()) {
                            jnts[v][k] = 0;
                            wgts[v][k] = 0.f;
                        } else {
                            jnts[v][k] = ji;
                        }
                    }
                }
                const size_t j_off = append_bin(bin, jnts.data(), jnts.size());
                const size_t j_view = views.size();
                views.push_back({j_off, jnts.size() * 4, 34962});
                prim.joints_acc = int(accessors.size());
                accessors.push_back({j_view, jnts.size(), 5121, "VEC4", false, {}, {}});

                const size_t w_off = append_bin(bin, wgts.data(), wgts.size());
                const size_t w_view = views.size();
                views.push_back({w_off, wgts.size() * 16, 34962});
                prim.weights_acc = int(accessors.size());
                accessors.push_back({w_view, wgts.size(), 5126, "VEC4", false, {}, {}});
            }

            // INDICES
            {
                std::vector<uint32_t> idx;
                idx.reserve(m.triangles.size() * 3);
                for (const auto &tri : m.triangles) {
                    if (tri[0] < m.positions.size() && tri[1] < m.positions.size() && tri[2] < m.positions.size()) {
                        idx.push_back(tri[0]);
                        idx.push_back(tri[1]);
                        idx.push_back(tri[2]);
                    }
                }
                if (idx.empty()) continue;
                const size_t off = append_bin(bin, idx.data(), idx.size());
                const size_t v_idx = views.size();
                views.push_back({off, idx.size() * 4, 34963});
                prim.idx_acc = int(accessors.size());
                accessors.push_back({v_idx, idx.size(), 5125, "SCALAR", false, {}, {}});
            }

            // MATERIAL
            if (textures && !m.material_textures.empty()) {
                int albedo = -1, normal = -1;
                for (const auto &ref : m.material_textures) {
                    if (albedo < 0 && is_albedo_param(ref.parameter_name)) albedo = ensure_image(ref.image_index);
                    else if (normal < 0 && is_normal_param(ref.parameter_name)) normal = ensure_image(ref.image_index);
                }
                if (albedo < 0) {
                    for (const auto &ref : m.material_textures) {
                        albedo = ensure_image(ref.image_index);
                        if (albedo >= 0) break;
                    }
                }
                if (albedo >= 0 || normal >= 0) {
                    prim.mat_idx = int(materials.size());
                    materials.push_back({m.material_name.empty() ? ("mat_" + std::to_string(mi)) : m.material_name,
                                         albedo, normal});
                }
            }

            mesh_nodes.push_back({m.name.empty() ? ("mesh_" + std::to_string(mi)) : m.name, prim});
        }

        if (mesh_nodes.empty()) return false;

        // Skeleton IBM
        int ibm_acc = -1;
        if (has_skin) {
            std::vector<std::array<float, 16>> ibms(skeleton->joints.size());
            for (size_t j = 0; j < skeleton->joints.size(); ++j) {
                const auto &r = skeleton->joints[j].inv_bind_rows;
                ibms[j] = {
                    r[0][0], r[1][0], r[2][0], 0.f,
                    r[0][1], r[1][1], r[2][1], 0.f,
                    r[0][2], r[1][2], r[2][2], 0.f,
                    r[0][3], r[1][3], r[2][3], 1.f
                };
            }
            const size_t off = append_bin(bin, ibms.data(), ibms.size());
            const size_t v_idx = views.size();
            views.push_back({off, ibms.size() * 64, 0});
            ibm_acc = int(accessors.size());
            accessors.push_back({v_idx, ibms.size(), 5126, "MAT4", false, {}, {}});
        }

        // Optional static/pose animation track
        int anim_time_acc = -1;
        struct AnimSamplerOut {
            size_t joint_idx{0};
            std::string path; // translation, rotation, scale
            int out_acc{-1};
        };
        std::vector<AnimSamplerOut> anim_samplers;
        if (has_skin && anim && anim->hierarchy_hash == skeleton->hierarchy_hash && !anim->samples.empty()) {
            const float t0 = 0.f;
            const size_t t_off = append_bin(bin, &t0, 1);
            const size_t t_view = views.size();
            views.push_back({t_off, 4, 0});
            anim_time_acc = int(accessors.size());
            accessors.push_back({t_view, 1, 5126, "SCALAR", true, {0.f, 0.f, 0.f}, {0.f, 0.f, 0.f}});
            for (const auto &smp : anim->samples) {
                if (smp.joint_index >= skeleton->joints.size()) continue;
                if (smp.channel_mask & 4u) {
                    const size_t off = append_bin(bin, smp.translation.data(), 3);
                    const size_t v_idx = views.size();
                    views.push_back({off, 12, 0});
                    const int acc = int(accessors.size());
                    accessors.push_back({v_idx, 1, 5126, "VEC3", false, {}, {}});
                    anim_samplers.push_back({smp.joint_index, "translation", acc});
                }
                if (smp.channel_mask & 2u) {
                    const size_t off = append_bin(bin, smp.rotation.data(), 4);
                    const size_t v_idx = views.size();
                    views.push_back({off, 16, 0});
                    const int acc = int(accessors.size());
                    accessors.push_back({v_idx, 1, 5126, "VEC4", false, {}, {}});
                    anim_samplers.push_back({smp.joint_index, "rotation", acc});
                }
                if (smp.channel_mask & 1u) {
                    const size_t off = append_bin(bin, smp.scale.data(), 3);
                    const size_t v_idx = views.size();
                    views.push_back({off, 12, 0});
                    const int acc = int(accessors.size());
                    accessors.push_back({v_idx, 1, 5126, "VEC3", false, {}, {}});
                    anim_samplers.push_back({smp.joint_index, "scale", acc});
                }
            }
        }

        pad_align4(bin, 0);

        // Build glTF 2.0 JSON
        std::ostringstream js;
        js << "{\"asset\":{\"version\":\"2.0\",\"generator\":\"uncharted2-native\"}";
        js << ",\"scene\":0,\"scenes\":[{\"nodes\":[";
        for (size_t i = 0; i < mesh_nodes.size(); ++i) {
            if (i) js << ",";
            js << i;
        }
        if (has_skin) {
            for (size_t j = 0; j < skeleton->joints.size(); ++j) {
                if (skeleton->joints[j].parent_index < 0) {
                    js << "," << (mesh_nodes.size() + j);
                }
            }
        }
        js << "]}]";

        // Nodes
        js << ",\"nodes\":[";
        for (size_t i = 0; i < mesh_nodes.size(); ++i) {
            if (i) js << ",";
            js << "{\"name\":\"" << json_escape(mesh_nodes[i].name) << "\",\"mesh\":" << i;
            if (has_skin && mesh_nodes[i].prim.joints_acc >= 0) js << ",\"skin\":0";
            js << "}";
        }
        if (has_skin) {
            std::vector<std::vector<size_t>> children(skeleton->joints.size());
            for (size_t j = 0; j < skeleton->joints.size(); ++j) {
                const int32_t p = skeleton->joints[j].parent_index;
                if (p >= 0 && size_t(p) < skeleton->joints.size()) children[size_t(p)].push_back(j);
            }
            for (size_t j = 0; j < skeleton->joints.size(); ++j) {
                const auto &jt = skeleton->joints[j];
                const auto q = safe_quat(jt.local_rotation);
                js << ",{\"name\":\"" << json_escape(jt.name) << "\"";
                js << ",\"translation\":[" << finite_f(jt.local_translation[0]) << "," << finite_f(jt.local_translation[1]) << "," << finite_f(jt.local_translation[2]) << "]";
                js << ",\"rotation\":[" << q[0] << "," << q[1] << "," << q[2] << "," << q[3] << "]";
                js << ",\"scale\":[" << finite_f(jt.local_scale[0], 1.f) << "," << finite_f(jt.local_scale[1], 1.f) << "," << finite_f(jt.local_scale[2], 1.f) << "]";
                if (!children[j].empty()) {
                    js << ",\"children\":[";
                    for (size_t c = 0; c < children[j].size(); ++c) {
                        if (c) js << ",";
                        js << (mesh_nodes.size() + children[j][c]);
                    }
                    js << "]";
                }
                js << "}";
            }
        }
        js << "]";

        // Meshes
        js << ",\"meshes\":[";
        for (size_t i = 0; i < mesh_nodes.size(); ++i) {
            if (i) js << ",";
            const auto &p = mesh_nodes[i].prim;
            js << "{\"name\":\"" << json_escape(mesh_nodes[i].name) << "\",\"primitives\":[{\"attributes\":{";
            js << "\"POSITION\":" << p.pos_acc;
            if (p.norm_acc >= 0) js << ",\"NORMAL\":" << p.norm_acc;
            if (p.uv_acc >= 0) js << ",\"TEXCOORD_0\":" << p.uv_acc;
            if (p.joints_acc >= 0) js << ",\"JOINTS_0\":" << p.joints_acc;
            if (p.weights_acc >= 0) js << ",\"WEIGHTS_0\":" << p.weights_acc;
            js << "},\"indices\":" << p.idx_acc;
            if (p.mat_idx >= 0) js << ",\"material\":" << p.mat_idx;
            js << "}]}";
        }
        js << "]";

        // Skin
        if (has_skin) {
            js << ",\"skins\":[{\"inverseBindMatrices\":" << ibm_acc << ",\"joints\":[";
            for (size_t j = 0; j < skeleton->joints.size(); ++j) {
                if (j) js << ",";
                js << (mesh_nodes.size() + j);
            }
            js << "]}]";
        }

        // Animations
        if (!anim_samplers.empty()) {
            js << ",\"animations\":[{\"name\":\"" << json_escape(anim->name) << "\",\"samplers\":[";
            for (size_t i = 0; i < anim_samplers.size(); ++i) {
                if (i) js << ",";
                js << "{\"input\":" << anim_time_acc << ",\"interpolation\":\"STEP\",\"output\":" << anim_samplers[i].out_acc << "}";
            }
            js << "],\"channels\":[";
            for (size_t i = 0; i < anim_samplers.size(); ++i) {
                if (i) js << ",";
                js << "{\"sampler\":" << i << ",\"target\":{\"node\":" << (mesh_nodes.size() + anim_samplers[i].joint_idx)
                   << ",\"path\":\"" << anim_samplers[i].path << "\"}}";
            }
            js << "]}]";
        }

        // Materials, Textures, Images
        if (!materials.empty()) {
            js << ",\"materials\":[";
            for (size_t i = 0; i < materials.size(); ++i) {
                if (i) js << ",";
                js << "{\"name\":\"" << json_escape(materials[i].name) << "\",\"pbrMetallicRoughness\":{\"metallicFactor\":0.0,\"roughnessFactor\":0.8";
                if (materials[i].base_color_tex >= 0) {
                    js << ",\"baseColorTexture\":{\"index\":" << materials[i].base_color_tex << "}";
                }
                js << "}";
                if (materials[i].normal_tex >= 0) {
                    js << ",\"normalTexture\":{\"index\":" << materials[i].normal_tex << "}";
                }
                js << "}";
            }
            js << "]";
        }
        if (!images.empty()) {
            js << ",\"textures\":[";
            for (size_t i = 0; i < images.size(); ++i) {
                if (i) js << ",";
                js << "{\"source\":" << i << "}";
            }
            js << "],\"images\":[";
            for (size_t i = 0; i < images.size(); ++i) {
                if (i) js << ",";
                js << "{\"bufferView\":" << images[i].view_idx << ",\"mimeType\":\"image/png\"}";
            }
            js << "]";
        }

        // Accessors
        js << ",\"accessors\":[";
        for (size_t i = 0; i < accessors.size(); ++i) {
            if (i) js << ",";
            const auto &a = accessors[i];
            js << "{\"bufferView\":" << a.buffer_view << ",\"componentType\":" << a.component_type
               << ",\"count\":" << a.count << ",\"type\":\"" << a.type << "\"";
            if (a.has_min_max) {
                if (a.type == "SCALAR") {
                    js << ",\"min\":[" << a.min_v[0] << "],\"max\":[" << a.max_v[0] << "]";
                } else {
                    js << ",\"min\":[" << a.min_v[0] << "," << a.min_v[1] << "," << a.min_v[2] << "]"
                       << ",\"max\":[" << a.max_v[0] << "," << a.max_v[1] << "," << a.max_v[2] << "]";
                }
            }
            js << "}";
        }
        js << "]";

        // BufferViews & Buffer
        js << ",\"bufferViews\":[";
        for (size_t i = 0; i < views.size(); ++i) {
            if (i) js << ",";
            js << "{\"buffer\":0,\"byteOffset\":" << views[i].offset << ",\"byteLength\":" << views[i].length;
            if (views[i].target) js << ",\"target\":" << views[i].target;
            js << "}";
        }
        js << "],\"buffers\":[{\"byteLength\":" << bin.size() << "}]}";

        std::string json_str = js.str();
        while ((json_str.size() & 3u) != 0) json_str.push_back(' ');

        const uint32_t total_len = uint32_t(12 + 8 + json_str.size() + 8 + bin.size());
        std::vector<uint8_t> glb;
        glb.reserve(total_len);
        write_le32_vec(glb, 0x46546C67u); // "glTF"
        write_le32_vec(glb, 2u);
        write_le32_vec(glb, total_len);
        write_le32_vec(glb, uint32_t(json_str.size()));
        write_le32_vec(glb, 0x4E4F534Au); // "JSON"
        glb.insert(glb.end(), json_str.begin(), json_str.end());
        write_le32_vec(glb, uint32_t(bin.size()));
        write_le32_vec(glb, 0x004E4942u); // "BIN\0"
        glb.insert(glb.end(), bin.begin(), bin.end());
        return write_binary_file(out_path, glb.data(), glb.size());
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool u2_export_WriteLevelJson(const std::filesystem::path &out_path,
                              const char *package_name,
                              const U2NativeLevelOffset &offset,
                              const std::vector<U2NativeCameraDefinition> &cameras,
                              const U2NativeLightTable &lights,
                              const U2NativeEffectTable *effects,
                              const std::vector<U2NativeActorPlacementPreview> *actors) {
    if (!package_name || !*package_name) return false;
    std::ostringstream js;
    js << "{\n  \"package\": \"" << json_escape(package_name) << "\",\n";
    js << "  \"level_offset\": [" << offset.translation[0] << ", " << offset.translation[1] << ", " << offset.translation[2] << "],\n";
    js << "  \"cameras\": [\n";
    for (size_t i = 0; i < cameras.size(); ++i) {
        const auto &c = cameras[i];
        js << "    {\"name\": \"" << json_escape(c.name) << "\", \"is_start\": " << (c.is_start ? "true" : "false")
           << ", \"position\": [" << c.position[0] << ", " << c.position[1] << ", " << c.position[2] << "]"
           << ", \"fov_x\": " << c.fov_x << ", \"fov_y\": " << c.fov_y
           << ", \"near\": " << c.near_plane << ", \"far\": " << c.far_plane << "}";
        if (i + 1 < cameras.size()) js << ",";
        js << "\n";
    }
    js << "  ],\n";
    js << "  \"light_probes\": " << lights.probes.size() << ",\n";
    js << "  \"dynamic_lights\": " << lights.dynamic_light_count << ",\n";
    js << "  \"sun_direction\": [" << lights.sun_direction[0] << ", " << lights.sun_direction[1] << ", " << lights.sun_direction[2] << "],\n";
    js << "  \"effects\": [";
    if (effects) {
        for (size_t i = 0; i < effects->fx_names.size(); ++i) {
            if (i) js << ", ";
            js << "\"" << json_escape(effects->fx_names[i]) << "\"";
        }
    }
    js << "],\n  \"actors\": [\n";
    if (actors) {
        for (size_t i = 0; i < actors->size(); ++i) {
            const auto &a = (*actors)[i];
            js << "    {\"name\": \"" << json_escape(a.name) << "\", \"asset\": \"" << json_escape(a.asset)
               << "\", \"position\": [" << a.position[0] << ", " << a.position[1] << ", " << a.position[2] << "]}";
            if (i + 1 < actors->size()) js << ",";
            js << "\n";
        }
    }
    js << "  ]\n}\n";
    return write_text_file(out_path, js.str());
}

bool u2_export_ExtractPakGlb(const char *pak_guest_path,
                             const char *out_dir,
                             bool is_level_pak,
                             U2AssetGlbExportStats *stats) {
    if (!pak_guest_path || !*pak_guest_path || !out_dir || !*out_dir) return false;
    U2AssetGlbExportStats local;
    U2AssetGlbExportStats *st = stats ? stats : &local;

    const std::string pak_stem = std::filesystem::path(pak_guest_path).stem().string();
    if (u2_cpp_PackageMgr_GetNativeRequestCount() >= 56) {
        u2_cpp_PackageMgr_ResetNativeRequestsForTests();
    }
    if (!u2_cpp_PackageMgr_RequestPackage(nullptr, pak_stem.c_str())) {
        ++st->paks_failed;
        return false;
    }
    ++st->paks_scanned;

    std::vector<U2NativeMeshPreview> meshes;
    if (!u2_cpp_PackageMgr_GetNativeGeometryPreview(pak_stem.c_str(), &meshes) || meshes.empty()) {
        ++st->skipped_no_geometry;
        return true;
    }

    // Collect & upgrade referenced material textures
    std::vector<U2NativeTexturePreview> textures;
    std::map<std::string, int32_t> tex_cache;
    for (size_t mi = 0; mi < meshes.size(); ++mi) {
        for (size_t ri = 0; ri < meshes[mi].material_textures.size(); ++ri) {
            auto &ref = meshes[mi].material_textures[ri];
            const std::string key = !ref.cooked_name.empty() ? ref.cooked_name : (std::to_string(mi) + ":" + std::to_string(ri));
            auto it = tex_cache.find(key);
            if (it != tex_cache.end()) {
                ref.image_index = it->second;
                continue;
            }
            U2NativeTexturePreview t;
            if (u2_cpp_PackageMgr_GetNativeMaterialTexturePreview(pak_stem.c_str(), mi, ri, &t)) {
                if (t.pixels.rgba.empty() && t.mipmaps.empty()) u2_native_DecodeResidentTextureForExport(&t);
                const int32_t idx = int32_t(textures.size());
                textures.push_back(std::move(t));
                tex_cache[key] = idx;
                ref.image_index = idx;
            } else {
                ref.image_index = -1;
            }
        }
    }

    U2NativeJointHierarchyPreview jh;
    const bool have_jh = u2_cpp_PackageMgr_GetNativeJointHierarchyPreview(pak_stem.c_str(), &jh) && !jh.joints.empty();
    U2NativeAnimClipPreview clip;
    const bool have_anim = have_jh && u2_cpp_PackageMgr_GetFirstNativeAnimPreview(pak_stem.c_str(), &clip);

    if (is_level_pak) {
        U2NativeTitleActorsPreview actors;
        if (u2_native_LoadLevelActorsPreview(pak_stem.c_str(), &actors)) {
            const int32_t tbase = int32_t(textures.size());
            for (auto &m : actors.meshes) {
                for (auto &r : m.material_textures) if (r.image_index >= 0) r.image_index += tbase;
                meshes.push_back(std::move(m));
            }
            for (auto &t : actors.textures) textures.push_back(std::move(t));
        }
        U2NativeTitleActorsPreview chars;
        if (u2_native_LoadLevelStartCharacters(pak_stem.c_str(), &chars)) {
            const int32_t tbase = int32_t(textures.size());
            for (auto &m : chars.meshes) {
                for (auto &r : m.material_textures) if (r.image_index >= 0) r.image_index += tbase;
                meshes.push_back(std::move(m));
            }
            for (auto &t : chars.textures) textures.push_back(std::move(t));
        }

        U2NativeLevelOffset offset{};
        u2_cpp_PackageMgr_GetNativeLevelOffset(pak_stem.c_str(), &offset);
        std::vector<U2NativeCameraDefinition> cams;
        for (size_t ci = 0; ci < 32; ++ci) {
            U2NativeCameraDefinition cam;
            if (!u2_cpp_PackageMgr_GetNativeCamera(pak_stem.c_str(), ci, &cam)) break;
            cams.push_back(std::move(cam));
        }
        U2NativeLightTable lights{};
        u2_cpp_PackageMgr_GetLightTable(pak_stem.c_str(), &lights);
        const U2NativeEffectTable *fx = u2_cpp_PackageMgr_GetEffectTable(pak_stem.c_str());
        const auto json_path = std::filesystem::path(out_dir) / "levels" / (pak_stem + ".json");
        if (u2_export_WriteLevelJson(json_path, pak_stem.c_str(), offset, cams, lights, fx,
                                     actors.placements.empty() ? nullptr : &actors.placements)) {
            ++st->json_written;
        }
    }

    const std::filesystem::path glb_path = std::filesystem::path(out_dir) /
        (is_level_pak ? "levels" : "actors") / (pak_stem + ".glb");
    if (u2_export_WriteGlb(glb_path, meshes, have_jh ? &jh : nullptr, have_anim ? &clip : nullptr, &textures)) {
        ++st->glb_written;
        st->meshes_exported += meshes.size();
        if (have_jh) ++st->skins_exported;
        if (have_anim) ++st->anims_exported;
    }
    return true;
}

bool u2_export_ExtractAllGlb(const char *host_u2data_main_dir,
                             const char *out_dir,
                             U2AssetGlbExportStats *out_stats) {
    if (!host_u2data_main_dir || !*host_u2data_main_dir || !out_dir || !*out_dir) return false;
    U2AssetGlbExportStats total;
    for (const char *sub : {"actor27/ps4", "pak22/ps4"}) {
        const bool is_level = std::strcmp(sub, "pak22/ps4") == 0;
        const std::filesystem::path dir = std::filesystem::path(host_u2data_main_dir) / sub;
        std::error_code ec;
        if (!std::filesystem::is_directory(dir, ec)) continue;
        for (const auto &ent : std::filesystem::directory_iterator(dir, ec)) {
            if (ent.path().extension() != ".pak") continue;
            const std::string guest = std::string("/app0/u2data/build/main/") + sub + "/" +
                                      ent.path().filename().string();
            u2_export_ExtractPakGlb(guest.c_str(), out_dir, is_level, &total);
        }
    }
    std::printf("[ExportGlb] paks=%zu failed=%zu glb=%zu json=%zu no_geom=%zu meshes=%zu skins=%zu anims=%zu out='%s'\n",
                total.paks_scanned, total.paks_failed, total.glb_written, total.json_written,
                total.skipped_no_geometry, total.meshes_exported, total.skins_exported, total.anims_exported, out_dir);
    if (out_stats) *out_stats = total;
    return total.glb_written > 0;
}
