from conan import ConanFile
from conan.tools.files import copy
from os.path import join

class Package(ConanFile):
	no_copy_source = True

	name = "vsm.cmake"
	version = "0.1"

	package_type = "build-scripts"
	exports_sources = "cmake/*"

	def layout(self):
		self.folders.generators = "build"

	def package(self):
		copy(
			self,
			"*.cmake",
			join(self.source_folder, "cmake"),
			join(self.package_folder, "cmake"))

	def package_info(self):
		self.cpp_info.includedirs = []
		self.cpp_info.libdirs = []
		self.cpp_info.builddirs.append("cmake")
		self.cpp_info.set_property("cmake_build_modules", ["cmake/vsm.cmake"])
