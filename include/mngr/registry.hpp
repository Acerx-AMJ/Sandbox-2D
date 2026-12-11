#pragma once
#include <string>
#include <unordered_map>
#include <vector>

// typedef

typedef unsigned char liquidlayer_t;
typedef unsigned char liquidid_t;

typedef unsigned short blockid_t;
typedef unsigned short furnitureid_t;
typedef unsigned short itemid_t;
typedef unsigned short droptableid_t;
typedef unsigned short recipeid_t;

// registry template

template<class T, typename ID>
struct Registry {
   const static ID npos = ID(-1);

   // 0 - nil
   size_t count = 0;
   std::vector<T> data;
   std::vector<std::string> dataNames;
   std::unordered_map<std::string, ID> dataIDs;

   // constructors

   Registry()
      : count(1), data{{}}, dataNames{""}, dataIDs{{"", 0}} {}

   Registry(const std::string &nilName, const T &nil)
      : count(1), data{nil}, dataNames{nilName}, dataIDs{{nilName, 0}} {}

   // getters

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

   size_t getCount() const {
      return count;
   }

   // setters

   // will reserve N + 1 to adjust for nil
   void reserve(size_t n) {
      dataNames.reserve(n + 1);
      data.reserve(n + 1);
      dataIDs.reserve(n + 1);
   }

   // to be used after reserve
   void push(const std::string &name) {
      dataNames.push_back(name);
      data.push_back({});
      dataIDs[name] = count;
      count += 1;
   }

   void set(const std::string &name, const T &obj) {
      ID id = dataIDs.at(name);
      data[id] = obj;
   }
};
