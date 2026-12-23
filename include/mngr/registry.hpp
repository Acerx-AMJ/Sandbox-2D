#pragma once
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

// Typedefs

typedef unsigned char liquidlayer_t;
typedef unsigned char liquidid_t;

typedef unsigned short blockid_t;
typedef unsigned short furnitureid_t;
typedef unsigned short itemid_t;
typedef unsigned short droptableid_t;
typedef unsigned short recipeid_t;

// Registry template

template<class T, typename ID>
struct Registry {
   // 0 - nil
   size_t count = 0;
   std::vector<T> data;
   std::vector<std::string> dataNames;
   std::unordered_map<std::string, ID> dataIDs;

   // Constructors

   Registry()
      : count(1), data{{}}, dataNames{""}, dataIDs{{"", 0}} {}

   Registry(const std::string &nilName, const T &nil)
      : count(1), data{nil}, dataNames{nilName}, dataIDs{{nilName, 0}} {}

   // Getters

   bool isIDValid(ID id) const {
      return id >= 0 && id < count;
   }

   bool isNameValid(const std::string &name) const {
      return dataIDs.find(name) != dataIDs.end();
   }

   T &get(ID id) {
      return data[id];
   }

   const T &get(ID id) const {
      return data[id];
   }

   ID getID(const std::string &name) const {
      return dataIDs.at(name);
   }

   const std::string &getName(ID id) const {
      return dataNames[id];
   }

   // Setters

   // Will reserve N + 1 to adjust for nil
   void reserve(size_t n) {
      dataNames.reserve(n + 1);
      data.reserve(n + 1);
      dataIDs.reserve(n + 1);
   }

   // To be used after reserve
   bool push(const std::string &name) {
      if (dataIDs.find(name) != dataIDs.end() || count > std::numeric_limits<ID>::max()) {
         return false;
      }
      dataNames.push_back(name);
      data.push_back({});
      dataIDs[name] = count;
      count += 1;
      return true;
   }

   void set(const std::string &name, const T &obj) {
      ID id = dataIDs.at(name);
      data[id] = obj;
   }
};
