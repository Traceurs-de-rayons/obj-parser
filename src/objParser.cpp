#include "obj-parser.hpp"
#include "triangulate.hpp"
#include "fast_float/fast_float.h"

#include <cctype>
#include <charconv>
#include <climits>
#include <cstring>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <filesystem>

namespace tdr::obj {

namespace {

using detail::Vec3;

struct LineContext {
	std::vector<ParseError>& errors;
	SourceLocation location;

	void report(const std::string& message) { errors.push_back({ location, message }); }
};

bool isSpace(char c) {
	return std::isspace(static_cast<unsigned char>(c));
}

bool isDigit(char c) {
	return std::isdigit(static_cast<unsigned char>(c));
}

std::string trimmed(const char* str) {
	while (isSpace(*str)) str++;

	const char* end = str + std::strlen(str);
	while (end > str && isSpace(end[-1])) end--;

	return std::string(str, end);
}

bool parseFloats(
	std::vector<float>& out,
	int count,
	const char* ptr,
	LineContext& line,
	const char* err
) {
	const char* end = ptr + std::strlen(ptr);
	float values[3];

	for (int i = 0; i < count; i++)
	{
		while (ptr < end && isSpace(*ptr)) ptr++;

		auto r = fast_float::from_chars(ptr, end, values[i]);
		if (r.ec != std::errc()) { line.report(err); return false; }
		ptr = r.ptr;
	}

	out.insert(out.end(), values, values + count);
	return true;
}

enum class Status { Absent, Ok, Error };

Status parseIndex(
	const char*& str,
	size_t count,
	int& out,
	const char* type,
	const char* name,
	LineContext& line
) {
	if (!isDigit(*str) && *str != '-') return Status::Absent;

	long long raw = 0;
	auto r = std::from_chars(str, str + std::strlen(str), raw);

	if (r.ec == std::errc::result_out_of_range || raw > INT_MAX || raw < -INT_MAX)
	{
		line.report(std::string(type) + " index too large");
		return Status::Error;
	}
	if (r.ec != std::errc())
	{
		line.report("Malformed face");
		return Status::Error;
	}
	str = r.ptr;

	long long index = raw > 0 ? raw - 1 : static_cast<long long>(count) + raw;
	if (raw == 0 || index < 0 || index >= static_cast<long long>(count))
	{
		line.report(std::string("Invalid ") + name + " index in face");
		return Status::Error;
	}

	out = static_cast<int>(index);
	return Status::Ok;
}

Status parseCorner(const char*& str, const Attrib& attrib, Index& corner, LineContext& line) {
	while (isSpace(*str)) str++;

	if (!*str) return Status::Absent;

	Status s = parseIndex(str, attrib.vertices.size() / 3, corner.vertexIndex, "vertex", "position", line);
	if (s == Status::Error) return s;
	if (s == Status::Absent) { line.report("Malformed face"); return Status::Error; }

	if (*str == '/')
	{
		str++;
		s = parseIndex(str, attrib.texcoords.size() / 2, corner.texcoordIndex, "uv", "UV", line);
		if (s == Status::Error) return s;

		if (*str == '/')
		{
			str++;
			s = parseIndex(str, attrib.normals.size() / 3, corner.normalIndex, "normal", "normal", line);
			if (s == Status::Error) return s;
		}
	}

	if (*str && !isSpace(*str)) { line.report("Malformed face"); return Status::Error; }
	return Status::Ok;
}

Vec3 position(const Attrib& attrib, const Index& corner) {
	const float* p = &attrib.vertices[3 * static_cast<size_t>(corner.vertexIndex)];
	return { p[0], p[1], p[2] };
}

}

void ObjReader::clear() {
	attrib_ = {};
	shapes_.clear();
	materials_.clear();
	errors_.clear();
}

bool ObjReader::parseFromFile(const std::string& path, ReaderConfig config) {
	if (config.filepath.empty())
		config.filepath = path;

	if (!std::filesystem::is_regular_file(path)) {
		clear();
		errors_.push_back({ { config.filepath }, "Not a regular file: " + path });
		return false;
	}

	std::ifstream in(path, std::ios_base::in);
	if (!in.is_open()) {
		clear();
		errors_.push_back({ { config.filepath }, "Cannot open file: " + path });
		return false;
	}

	return parseFromStream(in, config);
}

bool ObjReader::parseFromString(const std::string& text, const ReaderConfig& config) {
	std::istringstream in(text);
	return parseFromStream(in, config);
}

bool ObjReader::parseFromStream(std::istream& in, const ReaderConfig& config) {
	clear();

	attrib_.vertices.reserve(3 * 1024);
	attrib_.normals.reserve(3 * 1024);
	attrib_.texcoords.reserve(2 * 1024);

	std::unordered_map<std::string, int> materialIds;
	int currentMaterial = -1;

	std::vector<Index> corners;
	std::vector<Vec3> polygon;
	std::vector<uint32_t> triangles;

	std::string text;
	uint64_t lineCount = config.startLine - 1;

	while (std::getline(in, text))
	{
		lineCount++;
		uint64_t baseCol = (lineCount == config.startLine) ? config.startColumn : 1;

		const char* ptr = text.c_str();
		while (*ptr != '\0' && isSpace(*ptr)) ptr++;

		if (*ptr == '\0' || *ptr == '#') continue;

		// the file path is set once at the end, not copied for every line
		LineContext line{ errors_, { {}, lineCount, baseCol + static_cast<uint64_t>(ptr - text.c_str()) } };

		if (std::strncmp(ptr, "v ", 2) == 0)
			parseFloats(attrib_.vertices, 3, ptr + 2, line, "Malformed vertex");
		else if (std::strncmp(ptr, "vn ", 3) == 0)
			parseFloats(attrib_.normals, 3, ptr + 3, line, "Malformed normal direction");
		else if (std::strncmp(ptr, "vt ", 3) == 0)
			parseFloats(attrib_.texcoords, 2, ptr + 3, line, "Malformed uv");
		else if (std::strncmp(ptr, "o ", 2) == 0)
			shapes_.push_back({ trimmed(ptr + 2), {} });
		else if (std::strncmp(ptr, "usemtl ", 7) == 0)
		{
			std::string name = trimmed(ptr + 7);
			auto [it, inserted] = materialIds.try_emplace(name, static_cast<int>(materials_.size()));
			if (inserted)
				materials_.push_back({ name });
			currentMaterial = it->second;
		}
		else if (std::strncmp(ptr, "f ", 2) == 0)
		{
			corners.clear();
			const char* str = ptr + 2;

			Index corner;
			Status s;
			while ((s = parseCorner(str, attrib_, corner, line)) == Status::Ok)
			{
				corners.push_back(corner);
				corner = {};
			}
			if (s == Status::Error) continue;

			if (corners.size() < 3)
			{
				line.report("Invalid vertex count on the face");
				continue;
			}

			if (shapes_.empty())
				shapes_.push_back({ "Default", {} });
			Mesh& mesh = shapes_.back().mesh;

			if (!config.triangulate)
			{
				mesh.indices.insert(mesh.indices.end(), corners.begin(), corners.end());
				mesh.numFaceVertices.push_back(static_cast<uint32_t>(corners.size()));
				mesh.materialIds.push_back(currentMaterial);
				continue;
			}

			polygon.clear();
			for (const Index& c : corners)
				polygon.push_back(position(attrib_, c));

			triangles.clear();
			detail::triangulate(polygon, triangles);

			for (size_t t = 0; t + 2 < triangles.size(); t += 3)
			{
				mesh.indices.push_back(corners[triangles[t]]);
				mesh.indices.push_back(corners[triangles[t + 1]]);
				mesh.indices.push_back(corners[triangles[t + 2]]);
				mesh.numFaceVertices.push_back(3);
				mesh.materialIds.push_back(currentMaterial);
			}

				if (mesh.indices.empty())
					errors_.push_back({ { config.filepath }, "Obj file contains no faces" });
		}
	}

	for (ParseError& e : errors_)
		e.location.filepath = config.filepath;

	return valid();
}

}
