#include "level_resources.h"
#include "../camera/camera_orientation.h"
#include <cstring>
#include <bit>
#include <cmath>
#include <new>
#include <utility>
#include <stdexcept>

bool u2_native_ReadHavokBackgroundCollision(U2NativeHavokBackgroundCollision *out,
    const uint8_t *page, size_t page_size, size_t metadata_offset) {
    if (!out || !page) return false;
    const uintptr_t base = reinterpret_cast<uintptr_t>(page);
    if (page_size > UINTPTR_MAX - base || metadata_offset > page_size ||
        page_size - metadata_offset < 0x20 + 0x36) return false;
    auto le32 = [](const uint8_t *p) {
        return uint32_t{p[0]} | (uint32_t{p[1]} << 8) |
               (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
    };
    auto le64 = [](const uint8_t *p) {
        uint64_t value = 0;
        for (unsigned i = 0; i < 8; ++i) value |= uint64_t{p[i]} << (8 * i);
        return value;
    };
    const auto *meta = page + metadata_offset;
    constexpr char type[] = "COLLISION_DATA_HAVOK_BG";
    const uint64_t type_offset = le64(meta + 8);
    if (type_offset >= page_size || sizeof(type) > page_size - type_offset ||
        std::memcmp(page + type_offset, type, sizeof(type)) ||
        le32(meta + 0x14) != 0x12345) return false;
    const auto *bg = meta + 0x20;
    const uint32_t version = le32(bg);
    // Version >=3 also has an owner slot at +40 (4F754E..4F7555).
    if (version < 2 || (version >= 3 && page_size - metadata_offset < 0x68)) return false;
    auto extent = [base, page_size](uint64_t address, size_t count, size_t stride,
                                   size_t alignment, size_t *offset) {
        if (!address) return count == 0;
        if (address < base || address - base >= page_size || address % alignment ||
            count > (page_size - (address - base)) / stride) return false;
        *offset = static_cast<size_t>(address - base);
        return true;
    };
    const uint32_t count = le32(bg + 0x18), shapes = le32(bg + 0x30);
    size_t descriptors = 0, objects = 0, entries = 0, metadata = 0;
    if (!extent(le64(bg + 8), count, 24, 8, &descriptors) ||
        !extent(le64(bg + 0x10), count, 8, 8, &objects) ||
        !extent(le64(bg + 0x28), shapes, 2, 2, &entries) ||
        !extent(le64(bg + 0x20), 1, 0x1C, 8, &metadata)) return false;
    const uint32_t byte_count = le32(page + metadata + 0x18);
    size_t bytes = 0;
    // The original uses a signed count here (4F79B6..4F79BD).
    if (byte_count > INT32_MAX ||
        !extent(le64(page + metadata + 0x10), byte_count, 1, 1, &bytes)) return false;
    try {
        U2NativeHavokBackgroundCollision result;
        result.version = version;
        result.instance_count = count;
        result.shape_count = shapes;
        result.static_compound_flags = le32(bg + 0x1C);
        result.flag_34 = bg[0x34];
        result.mode_flag = bg[0x35];
        for (size_t i = 0; i < 4; ++i) result.metadata_20[i] = le32(page + metadata + i * 4);
        result.metadata_bytes.assign(page + bytes, page + bytes + byte_count);
        result.instances.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            const auto *descriptor = page + descriptors + i * 24;
            size_t object = 0, opaque = 0, records = 0;
            const uint32_t record_count = le32(descriptor + 0x10);
            // 4F7634 writes through object+50 (16 bytes). The descriptor's
            // first pointer is only installed at object+08, never dereferenced
            // here: validate its location without inventing a storage size.
            if (!extent(le64(page + objects + i * 8), 1, 0x60, 16, &object) ||
                !extent(le64(descriptor), 1, 1, 1, &opaque) ||
                !extent(le64(descriptor + 8), record_count, 12, 4, &records)) return false;
            U2NativeHavokBackgroundCollision::Instance instance;
            instance.count_20 = le32(page + object + 0x20);
            instance.records.reserve(record_count);
            for (size_t j = 0; j < record_count; ++j) {
                const auto *record = page + records + j * 12;
                instance.records.push_back({le32(record), le32(record + 4), le32(record + 8)});
            }
            result.instances.push_back(std::move(instance));
        }
        result.shape_entries.reserve(shapes);
        for (size_t i = 0; i < shapes; ++i) {
            const auto *entry = page + entries + i * 2;
            result.shape_entries.push_back(uint16_t(entry[0]) | (uint16_t(entry[1]) << 8));
        }
        result.decoded = true;
        *out = std::move(result);
        return true;
    } catch (const std::bad_alloc &) { return false; }
      catch (const std::length_error &) { return false; }
}

bool u2_native_ReadEffectTable(U2NativeEffectTable *out, const uint8_t *page,
                               size_t page_size, size_t metadata_offset) {
    if (!out || !page) return false;
    const uintptr_t base = reinterpret_cast<uintptr_t>(page);
    if (page_size > UINTPTR_MAX - base || metadata_offset > page_size ||
        page_size - metadata_offset < 0x40) return false;
    auto le32 = [](const uint8_t *p) {
        return uint32_t{p[0]} | (uint32_t{p[1]} << 8) |
               (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
    };
    auto le64 = [](const uint8_t *p) {
        uint64_t value = 0;
        for (unsigned i = 0; i < 8; ++i) value |= uint64_t{p[i]} << (8 * i);
        return value;
    };
    const auto *meta = page + metadata_offset;
    constexpr char type[] = "EFFECT_TABLE";
    const uint64_t type_offset = le64(meta + 8);
    if (type_offset >= page_size || sizeof(type) > page_size - type_offset ||
        std::memcmp(page + type_offset, type, sizeof(type)) != 0 ||
        le32(meta + 0x14) != 0x00012345) return false;
    auto in_page = [base, page_size](uint64_t address, size_t bytes, size_t *offset) {
        if (address < base || address - base >= page_size ||
            bytes > page_size - (address - base)) return false;
        *offset = static_cast<size_t>(address - base);
        return true;
    };
    const uint32_t entry_count = le32(meta + 0x20);
    size_t entries_offset = 0;
    if (!in_page(le64(meta + 0x28), 0, &entries_offset) ||
        entry_count > (page_size - entries_offset) / 24) return false;
    try {
        U2NativeEffectTable result;
        result.variant_count = le32(meta + 0x24);
        auto read_names = [&](uint64_t address, std::vector<std::string> &names) {
            size_t table = 0;
            if (!in_page(address, 8, &table)) return false;
            const uint64_t count = le64(page + table);
            const size_t pointers = table + 8;
            if (count > (page_size - pointers) / 8) return false;
            names.reserve(static_cast<size_t>(count));
            for (size_t i = 0; i < count; ++i) {
                size_t name = 0;
                if (!in_page(le64(page + pointers + i * 8), 1, &name)) return false;
                const auto *start = page + name;
                const auto *end = static_cast<const uint8_t *>(std::memchr(start, 0, page_size - name));
                if (!end) return false;
                names.emplace_back(reinterpret_cast<const char *>(start), end - start);
            }
            return true;
        };
        if (!read_names(le64(meta + 0x30), result.fx_names) ||
            !read_names(le64(meta + 0x38), result.technique_names)) return false;
        result.entries.reserve(entry_count);
        for (size_t i = 0; i < entry_count; ++i) {
            const auto *entry = page + entries_offset + i * 24;
            size_t shader = 0;
            if (!in_page(le64(entry), 1, &shader)) return false;
            result.entries.push_back({static_cast<uint64_t>(shader), le64(entry + 0x10)});
        }
        result.decoded = true;
        *out = std::move(result);
        return true;
    } catch (const std::bad_alloc &) { return false; }
      catch (const std::length_error &) { return false; }
}

// BigPackageLoginResItem 0x48EF3B..0x48EF61 (data-loading.cpp):
// StringId LEVEL_INFO_1 = 0xDD7F3F25, uint32 metadata+0x20 -> Level+0xA50.
// Here the destination is a host-owned property, never a guessed guest object.
bool u2_native_LoginLevelInfo(U2NativeLevelInfo *level, const uint8_t *page,
                             size_t page_size, size_t metadata_offset) {
    if (!level || level->loaded || !page || metadata_offset > page_size ||
        36 > page_size - metadata_offset) return false;
    uint64_t type_offset = 0;
    for (unsigned i = 0; i < 8; ++i)
        type_offset |= uint64_t{page[metadata_offset + 8 + i]} << (i * 8);
    constexpr char type[] = "LEVEL_INFO_1";
    if (type_offset > page_size || sizeof(type) > page_size - type_offset ||
        std::memcmp(page + type_offset, type, sizeof(type)) != 0) return false;
    const auto *p = page + metadata_offset + 0x20;
    const uint32_t value = uint32_t{p[0]} | (uint32_t{p[1]} << 8) |
                           (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
    level->value = value;
    level->loaded = true;
    return true;
}

// LEVEL_OFFSET_1 hash A0C08245: 48E9E5..48EA2B copies three floats
// from metadata+20/+24/+28 into Level+20/+24/+28, with a null owner check.
bool u2_native_ReadLevelOffset(U2NativeLevelOffset *out, const uint8_t *page,
                              size_t page_size, size_t metadata_offset) {
    if (!out || !page || metadata_offset > page_size || 44 > page_size - metadata_offset)
        return false;
    uint64_t type_offset = 0;
    for (unsigned i = 0; i < 8; ++i)
        type_offset |= uint64_t{page[metadata_offset + 8 + i]} << (8 * i);
    constexpr char type[] = "LEVEL_OFFSET_1";
    if (type_offset > page_size || sizeof(type) > page_size - type_offset ||
        std::memcmp(page + type_offset, type, sizeof(type)) != 0) return false;
    U2NativeLevelOffset result;
    for (size_t axis = 0; axis < 3; ++axis) {
        const auto *p = page + metadata_offset + 0x20 + axis * 4;
        const uint32_t bits = uint32_t{p[0]} | (uint32_t{p[1]} << 8) |
                              (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
        result.translation[axis] = std::bit_cast<float>(bits);
        if (!std::isfinite(result.translation[axis])) return false;
    }
    result.decoded = true;
    *out = result;
    return true;
}

// CameraManager message F2ACC8EC: 43535C/43536B read count/records,
// 435376/43538C use the record name, 435A21..435A2C use position +8/+C/+10,
// 4355E6..435629 read orientation vectors +20/+14 on the null +40 branch,
// and 435B28 advances by 0x48. Projection fields remain opaque.
bool u2_native_ReadCameraDefinitions(std::vector<U2NativeCameraDefinition> *out,
                                     const uint8_t *page, size_t page_size,
                                     size_t metadata_offset) {
    if (!out || !page || metadata_offset > page_size || 48 > page_size - metadata_offset)
        return false;
    auto le32 = [](const uint8_t *p) {
        return uint32_t{p[0]} | (uint32_t{p[1]} << 8) |
               (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
    };
    auto le64 = [](const uint8_t *p) {
        uint64_t value = 0;
        for (unsigned i = 0; i < 8; ++i) value |= uint64_t{p[i]} << (8 * i);
        return value;
    };
    constexpr char type[] = "CAMERA_TABLE_1";
    const uint64_t type_offset = le64(page + metadata_offset + 8);
    if (type_offset > page_size || sizeof(type) > page_size - type_offset ||
        std::memcmp(page + type_offset, type, sizeof(type)) != 0) return false;

    // Check address arithmetic before converting a serialized pointer into an
    // offset. Reject cross-page references until that case is established.
    const auto base = reinterpret_cast<uintptr_t>(page);
    auto offset_in_page = [base, page_size](uint64_t address, size_t bytes, size_t *offset) {
        if (address < base || address - base > page_size ||
            bytes > page_size - (address - base)) return false;
        *offset = static_cast<size_t>(address - base);
        return true;
    };
    const uint32_t count = le32(page + metadata_offset + 0x20);
    size_t records = 0;
    if (count && (!offset_in_page(le64(page + metadata_offset + 0x28), 0, &records) ||
                  count > (page_size - records) / 0x48)) return false;
    try {
        std::vector<U2NativeCameraDefinition> result;
        result.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            const auto *record = page + records + i * 0x48;
            size_t name_offset = 0;
            if (!offset_in_page(le64(record), 1, &name_offset)) return false;
            const auto *start = page + name_offset;
            const auto *end = static_cast<const uint8_t *>(std::memchr(start, 0, page_size - name_offset));
            if (!end) return false;
            U2NativeCameraDefinition camera;
            camera.name.assign(reinterpret_cast<const char *>(start), end - start);
            camera.is_start = camera.name.find("_cam_start_") != std::string::npos;
            camera.uses_external_transform = le64(record + 0x40) != 0;
            for (size_t axis = 0; axis < 3; ++axis) {
                camera.position[axis] = std::bit_cast<float>(le32(record + 8 + axis * 4));
                camera.orientation_axis_a[axis] = std::bit_cast<float>(le32(record + 0x20 + axis * 4));
                camera.orientation_axis_b[axis] = std::bit_cast<float>(le32(record + 0x14 + axis * 4));
                if (!std::isfinite(camera.position[axis]) ||
                    !std::isfinite(camera.orientation_axis_a[axis]) ||
                    !std::isfinite(camera.orientation_axis_b[axis])) return false;
            }
            camera.fov_x = std::bit_cast<float>(le32(record + 0x2C));
            camera.fov_y = std::bit_cast<float>(le32(record + 0x30));
            camera.near_plane = std::bit_cast<float>(le32(record + 0x34));
            camera.far_plane = std::bit_cast<float>(le32(record + 0x38));
            if (!std::isfinite(camera.fov_x) || !std::isfinite(camera.fov_y) ||
                !std::isfinite(camera.near_plane) || !std::isfinite(camera.far_plane)) return false;
            camera.orientation_calculated = u2_native_CalculateCameraOrientation(camera, &camera.orientation_xyzw);
            result.push_back(std::move(camera));
        }
        *out = std::move(result);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

// LIGHT_TABLE_1 wire format: 240-byte records, decoded by field rather than
// aliasing the serialized bytes as host structs. Publish only a complete table.
bool u2_native_ReadLightTable(U2NativeLightTable *out, const uint8_t *page,
                              size_t page_size, size_t metadata_offset) {
    if (!out || !page || metadata_offset > page_size || page_size-metadata_offset < 0x70) return false;
    auto le32=[](const uint8_t *p) {
        return uint32_t(p[0]) | (uint32_t(p[1])<<8) | (uint32_t(p[2])<<16) | (uint32_t(p[3])<<24);
    };
    auto le64=[](const uint8_t *p) {
        uint64_t value=0;
        for(unsigned i=0;i<8;++i) value|=uint64_t(p[i])<<(8*i);
        return value;
    };
    const auto *meta=page+metadata_offset;
    constexpr char type[]="LIGHT_TABLE_1";
    const uint64_t type_offset=le64(meta+8);
    if(type_offset>page_size || sizeof(type)>page_size-type_offset ||
       std::memcmp(page+type_offset,type,sizeof(type)) || le32(meta+0x14)!=0x00012345) return false;
    const uintptr_t base=reinterpret_cast<uintptr_t>(page);
    auto in_page=[&](uint64_t address,size_t bytes,size_t *offset) {
        if(address<base || address-base>page_size || bytes>page_size-(address-base)) return false;
        *offset=size_t(address-base);return true;
    };
    U2NativeLightTable result;
    const uint64_t dynamic=le64(meta+0x20);
    size_t dynamic_offset=0;
    if(dynamic) {
        if(!in_page(dynamic,1,&dynamic_offset)) return false;
        // The table's leading byte stores the dynamic-light count.
        result.dynamic_light_count=page[dynamic_offset];
    }
    const uint64_t sun_ptr=le64(meta+0x58);
    size_t sun_offset=0;
    if(sun_ptr && in_page(sun_ptr,0x24,&sun_offset)) {
        float params[6]{};
        bool params_finite=true;
        for(size_t i=0;i<6;++i) {
            params[i]=std::bit_cast<float>(le32(page+sun_offset+i*4));
            params_finite&=std::isfinite(params[i]);
        }
        if(params_finite) {
            result.has_sun_params=true;
            for(size_t i=0;i<6;++i) result.sun_params[i]=params[i];
        }
        float dir[3]{};
        bool finite=true;
        for(size_t i=0;i<3;++i) {
            dir[i]=std::bit_cast<float>(le32(page+sun_offset+0x18+i*4));
            finite&=std::isfinite(dir[i]);
        }
        const float len2=dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2];
        if(finite && len2>1e-12f) {
            result.has_sun_direction=true;
            for(size_t i=0;i<3;++i) result.sun_direction[i]=dir[i];
        }
    }
    const uint32_t count=le32(meta+0x3C);
    const uint64_t pointer=le64(meta+0x68);
    size_t records=0;
    if(pointer && !in_page(pointer,0,&records)) return false;
    if(count && (!pointer || count>(page_size-records)/240)) return false;
    try {
        result.probes.resize(count);
        for(size_t i=0;i<count;++i) {
            auto &probe=result.probes[i];
            for(size_t j=0;j<60;++j) {
                const float value=std::bit_cast<float>(le32(page+records+i*240+j*4));
                if(!std::isfinite(value)) return false;
                if(j<3) probe.position[j]=value;
                else if(j<30) probe.sh_direct[j-3]=value;
                else if(j<57) probe.sh_indirect[j-30]=value;
                else probe.sky_visibility[j-57]=value;
            }
        }
        result.decoded=true;*out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_VerifyCatalogMetadataItem(const char *expected_type, const uint8_t *page,
                                         size_t page_size, size_t metadata_offset,
                                         std::string *name_out) {
    if (!expected_type || !*expected_type || !page || metadata_offset > page_size ||
        0x20 > page_size - metadata_offset) {
        return false;
    }
    const auto read_u64 = [&](size_t off) {
        uint64_t v = 0;
        for (unsigned b = 0; b < 8; ++b) v |= uint64_t{page[off + b]} << (b * 8);
        return v;
    };
    const uint64_t name_off = read_u64(metadata_offset + 0);
    const uint64_t type_off = read_u64(metadata_offset + 8);
    const size_t type_len = std::strlen(expected_type) + 1;
    if (type_off > page_size || type_len > page_size - type_off ||
        std::memcmp(page + type_off, expected_type, type_len) != 0) {
        return false;
    }
    if (name_out) {
        name_out->clear();
        if (name_off < page_size) {
            const char *s = reinterpret_cast<const char *>(page + name_off);
            const size_t max_len = std::min<size_t>(256, page_size - name_off);
            const void *nul = std::memchr(s, '\0', max_len);
            if (nul) name_out->assign(s, static_cast<const char *>(nul) - s);
        }
    }
    return true;
}
