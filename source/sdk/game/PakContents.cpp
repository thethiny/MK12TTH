#include "PakContents.h"

#include <climits>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <fstream>
#include <algorithm>

namespace PakContents {
	constexpr uint32_t	PAK_MAGIC				= 0x5A6F12E1;
	constexpr size_t	PAK_FOOTER_SEARCH		= 300; // around 221 max
	constexpr int32_t	PAK_PATH_HASH_INDEX		= 10;
	constexpr int32_t	PAK_COMPRESSION_BLOCKS	= 3;
	constexpr int32_t	PAK_TIMESTAMPS			= 1;
	constexpr size_t	MAX_INDEX_SIZE			= 64 * 1024 * 1024;

	constexpr char		UTOC_MAGIC[]			= "-==--==--==--==-";
	constexpr uint8_t	UTOC_PERFECT_HASH		= 4;
	constexpr uint8_t	UTOC_PERFECT_HASH_OVERFLOW = 5;
	// Flags
	constexpr uint8_t	UTOC_ENCRYPTED			= 2;
	constexpr uint8_t	UTOC_SIGNED				= 4;
	constexpr uint8_t	UTOC_INDEXED			= 8;
	constexpr uint32_t	NONE					= 0xFFFFFFFF;

	class PakReader {
	public:
		PakReader(const std::vector<uint8_t>& data, size_t start = 0) : bytes(data), at(start) {}

		bool Ok() const { return !failed; }
		void Skip(size_t count)
		{
			Need(count);
			at += count;
		}

		template <typename T>
		T Read()
		{
			T value = {};

			if (Need(sizeof(T)))
				memcpy(&value, bytes.data() + at, sizeof(T));

			at += sizeof(T);
			return value;
		}

		std::wstring ReadString()
		{
			int32_t length = Read<int32_t>();

			std::wstring text;

			if (length > 0 && Need(length))
			{
				for (int32_t i = 0; i < length - 1; i++) // Ansi, ends with a 0
					text += (wchar_t)bytes[at + i];

				at += length;
			}
			else if (length < 0 && length != INT32_MIN && Need((size_t)-length * 2))
			{
				text.assign((const wchar_t*)(bytes.data() + at), (size_t)-length - 1);
				at += (size_t)-length * 2;
			}

			return text;
		}

	private:
		bool Need(size_t count)
		{
			if (failed || at + count > bytes.size() || at + count < at)
				failed = true;

			return !failed;
		}

		const std::vector<uint8_t>& bytes;
		size_t at;
		bool failed = false;
	};

	bool ReadBytes(std::ifstream& file, uint64_t offset, uint64_t size, std::vector<uint8_t>& out)
	{
		if (size > MAX_INDEX_SIZE)
			return false;

		out.resize((size_t)size);
		file.seekg((std::streamoff)offset);
		file.read((char*)out.data(), (std::streamsize)size);
		return (uint64_t)file.gcount() == size;
	}

	std::wstring Normalize(std::wstring path)
	{
		for (size_t i = 0; i < path.size(); i++)
		{
			if (path[i] == L'\\')
				path[i] = L'/';
			else
				path[i] = (wchar_t)towlower(path[i]);
		}

		while (path.rfind(L"../", 0) == 0)
			path.erase(0, 3);

		while (!path.empty() && path[0] == L'/')
			path.erase(0, 1);

		return path;
	}

	PakListing ReadPak(const std::wstring& path)
	{
		PakListing out;

		std::ifstream File(path.c_str(), std::ios::binary);
		if (!File)
			return out;

		File.seekg(0, std::ios::end);
		uint64_t fileSize = (uint64_t)File.tellg();
		size_t tailSize = PAK_FOOTER_SEARCH;
		if (fileSize < PAK_FOOTER_SEARCH)
			tailSize = (size_t)fileSize;

		std::vector<uint8_t> tail;
		if (!ReadBytes(File, fileSize - tailSize, tailSize, tail))
			return out;

		// Footer: [guid][encrypted] magic, version, index offset, index size
		size_t magic = std::string::npos;

		size_t last = 0;
		if (tailSize >= 4)
			last = tailSize - 4;

		for (size_t i = last; i-- > 0;)
		{
			if (!memcmp(tail.data() + i, &PAK_MAGIC, 4))
			{
				magic = i;
				break;
			}
		}

		if (magic == std::string::npos)
			return out;

		PakReader footer(tail, magic + 4);
		int32_t version = footer.Read<int32_t>();
		int64_t indexOffset = footer.Read<int64_t>();
		int64_t indexSize = footer.Read<int64_t>();
		bool isEncryptedIndex = magic >= 1 && version >= 4 && tail[magic - 1] != 0;

		std::vector<uint8_t> index;
		if (!footer.Ok() || isEncryptedIndex || indexOffset < 0 || indexSize <= 0 || !ReadBytes(File, indexOffset, indexSize, index))
			return out;

		PakReader in(index);
		std::wstring mountPoint = in.ReadString();
		int32_t count = in.Read<int32_t>();

		if (version >= PAK_PATH_HASH_INDEX)
		{
			in.Skip(8); // Path hash seed

			if (in.Read<uint32_t>())
				in.Skip(8 + 8 + 20); // Path hash index offset, size, hash

			if (!in.Read<uint32_t>())
				return out; // Hashes only

			int64_t directoryOffset = in.Read<int64_t>();

			int64_t directorySize = in.Read<int64_t>();

			std::vector<uint8_t> directory;
			if (!in.Ok() || !ReadBytes(File, directoryOffset, directorySize, directory))
				return out;

			PakReader dirs(directory);
			int32_t dirCount = dirs.Read<int32_t>();

			for (int32_t i = 0; i < dirCount && dirs.Ok(); i++)
			{
				std::wstring dirName = dirs.ReadString();

				int32_t fileCount = dirs.Read<int32_t>();

				for (int32_t j = 0; j < fileCount && dirs.Ok(); j++)
				{
					std::wstring fileName = dirs.ReadString();
					dirs.Skip(4); // Entry location
					out.files.push_back(Normalize(mountPoint + dirName + fileName));
				}
			}

			out.isRead = dirs.Ok();
			return out;
		}

		// Older versions
		for (int32_t i = 0; i < count && in.Ok(); i++)
		{
			std::wstring fileName = in.ReadString();
			in.Skip(8 + 8 + 8); // Offset, size, uncompressed size

			int32_t compression = in.Read<int32_t>();

			if (version <= PAK_TIMESTAMPS)
				in.Skip(8);

			in.Skip(20); // Hash

			if (version >= PAK_COMPRESSION_BLOCKS)
			{
				if (compression)
					in.Skip((size_t)in.Read<int32_t>() * 16);

				in.Skip(1 + 4); // Flags, block size
			}

			out.files.push_back(Normalize(mountPoint + fileName));
		}

		out.isRead = in.Ok();
		return out;
	}

	PakListing ReadUtoc(const std::wstring& path)
	{
		PakListing out;

		std::ifstream File(path.c_str(), std::ios::binary);
		if (!File)
			return out;

		File.seekg(0, std::ios::end);
		uint64_t fileSize = (uint64_t)File.tellg();

		std::vector<uint8_t> toc;
		if (!ReadBytes(File, 0, fileSize, toc) || toc.size() < 0x90 || memcmp(toc.data(), UTOC_MAGIC, 16))
			return out;

		PakReader header(toc, 16);
		uint8_t version = header.Read<uint8_t>();
		header.Skip(3);
		uint32_t headerSize = header.Read<uint32_t>();
		uint32_t entryCount = header.Read<uint32_t>();
		uint32_t blockCount = header.Read<uint32_t>();
		header.Skip(4); // Block entry size
		uint32_t methodCount = header.Read<uint32_t>();
		uint32_t methodLength = header.Read<uint32_t>();
		header.Skip(4); // Block size
		uint32_t directorySize = header.Read<uint32_t>();

		uint8_t flags = toc[0x50];

		uint32_t hashSeedCount = *(uint32_t*)(toc.data() + 0x54);

		uint32_t noHashCount = *(uint32_t*)(toc.data() + 0x60);

		if (!(flags & UTOC_INDEXED) || (flags & UTOC_ENCRYPTED))
			return out;

		// Directory index, after the chunk tables
		PakReader in(toc, headerSize);
		in.Skip((size_t)entryCount * (12 + 10)); // Chunk ids, offsets

		if (version >= UTOC_PERFECT_HASH)
			in.Skip((size_t)hashSeedCount * 4);

		if (version >= UTOC_PERFECT_HASH_OVERFLOW)
			in.Skip((size_t)noHashCount * 4);

		in.Skip((size_t)blockCount * 12 + (size_t)methodCount * methodLength);

		if (flags & UTOC_SIGNED)
		{
			int32_t hashSize = in.Read<int32_t>();
			in.Skip((size_t)hashSize * 2 + (size_t)blockCount * 20);
		}

		std::wstring mountPoint = in.ReadString();
		struct TocDir {
			uint32_t Name, FirstChild, NextSibling, FirstFile;
		};
		struct TocFile {
			uint32_t Name, NextFile, UserData;
		};
		std::vector<TocDir> Dirs(in.Read<uint32_t>());

		for (size_t i = 0; i < Dirs.size(); i++)
			Dirs[i] = in.Read<TocDir>();

		std::vector<TocFile> Entries(in.Read<uint32_t>());

		for (size_t i = 0; i < Entries.size(); i++)
			Entries[i] = in.Read<TocFile>();

		std::vector<std::wstring> Strings(in.Read<uint32_t>());

		for (size_t i = 0; i < Strings.size(); i++)
			Strings[i] = in.ReadString();

		if (!in.Ok() || Dirs.empty())
			return out;

		struct TocVisit {
			uint32_t dir;
			std::wstring szPath;
		};
		std::vector<TocVisit> stack;

		TocVisit root = {};
		root.szPath = mountPoint;
		stack.push_back(root);

		size_t steps = 0;
		size_t maxSteps = (Dirs.size() + Entries.size()) * 2 + 16;

		while (!stack.empty() && steps++ < maxSteps)
		{
			TocVisit current = stack.back();
			stack.pop_back();
			if (current.dir >= Dirs.size())
				continue;

			const TocDir& tocDir = Dirs[current.dir];

			std::wstring dirPath = current.szPath;

			if (tocDir.Name != NONE && tocDir.Name < Strings.size())
				dirPath += Strings[tocDir.Name] + L"/";

			for (uint32_t fileIndex = tocDir.FirstFile; fileIndex != NONE && fileIndex < Entries.size() && steps++ < maxSteps; fileIndex = Entries[fileIndex].NextFile)
			{
				if (Entries[fileIndex].Name < Strings.size())
					out.files.push_back(Normalize(dirPath + Strings[Entries[fileIndex].Name]));
			}

			for (uint32_t childIndex = tocDir.FirstChild; childIndex != NONE && childIndex < Dirs.size() && steps++ < maxSteps; childIndex = Dirs[childIndex].NextSibling)
			{
				TocVisit child = {};
				child.dir = childIndex;
				child.szPath = dirPath;
				stack.push_back(child);
			}
		}

		out.isRead = true;
		return out;
	}
}
