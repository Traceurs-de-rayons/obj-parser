#pragma once

#include <cstdint>
#include <istream>
#include <string>
#include <vector>

namespace tdr::obj {

struct SourceLocation {
	std::string filepath;
	uint64_t line   = UINT64_MAX;
	uint64_t column = UINT64_MAX;

	std::string format() const {
		std::string out;
		if (!filepath.empty())     out += filepath + ":";
		if (line != UINT64_MAX)    out += std::to_string(line) + ":";
		if (column != UINT64_MAX)  out += std::to_string(column) + ":";
		return out;
	}
};

struct ParseError {
	SourceLocation location;
	std::string message;

	std::string getError() const { return location.format() + " " + message; }
};

struct Attrib {
	std::vector<float> vertices;
	std::vector<float> normals;
	std::vector<float> texcoords;
};

struct Index {
	int vertexIndex = -1;
	int normalIndex = -1;
	int texcoordIndex = -1;

	bool operator==(const Index& other) const noexcept {
		return vertexIndex == other.vertexIndex
			&& normalIndex == other.normalIndex
			&& texcoordIndex == other.texcoordIndex;
	}
};

struct Mesh {
	std::vector<Index> indices;
	std::vector<uint32_t> numFaceVertices;
	std::vector<int> materialIds;
};

struct Shape {
	std::string name;
	Mesh mesh;
};

struct Material {
	std::string name;
};

struct ReaderConfig {
	bool triangulate = true;

	std::string filepath;

	uint64_t startLine = 1;
	uint64_t startColumn = 1;
};

class ObjReader {

public:
	bool parseFromFile(const std::string& path, ReaderConfig config = {});
	bool parseFromString(const std::string& text, const ReaderConfig& config = {});
	bool parseFromStream(std::istream& in, const ReaderConfig& config = {});

	bool valid() const { return errors_.empty(); }
	const std::vector<ParseError>& getErrors() const { return errors_; }

	const Attrib& getAttrib() const { return attrib_; }
	const std::vector<Shape>& getShapes() const { return shapes_; }
	const std::vector<Material>& getMaterials() const { return materials_; }

private:
	Attrib attrib_;
	std::vector<Shape> shapes_;
	std::vector<Material> materials_;
	std::vector<ParseError> errors_;

	void clear();

};

}
