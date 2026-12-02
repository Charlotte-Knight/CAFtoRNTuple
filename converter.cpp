#include "duneanaobj/StandardRecord/StandardRecord.h"
#include "duneanaobj/StandardRecord/SRGlobal.h"

#include "TChain.h"
#include "TFile.h"
#include "ROOT/RNTupleModel.hxx"
#include "ROOT/RNTupleWriter.hxx"

int convertCAFtoRNTuple(int argc, char const *argv[], TFile &file, bool isfd) {

  int ifirst = 2;
  std::string caftreepath = "cafTree";
  if(isfd){
    caftreepath = "cafmaker/cafTree";
    ifirst++;
  }

  TChain ch(caftreepath.c_str());

  for(int i = ifirst; i < argc; ++i){
    ch.Add(argv[i]);
  }

  caf::StandardRecord *SR = nullptr;
  if (!ch.GetBranch("rec")) {
    std::cerr << "Error: branch 'rec' not found in cafTree."
              << " Check input file content and loaded dictionaries." << std::endl;
    return 2;
  }

  ch.SetBranchStatus("*", 1);
  ch.SetBranchAddress("rec", &SR);

  Long64_t ents = ch.GetEntries();
  if (ents <= 0) {
    std::cerr << "Error: no entries found in cafTree." << std::endl;
    return 3;
  }

  if (ch.GetEntry(0) <= 0 || SR == nullptr) {
    std::cerr << "Error: failed to read first entry from cafTree rec branch."
              << " Dictionaries may be missing at runtime." << std::endl;
    return 4;
  }

  auto model = ROOT::RNTupleModel::Create();
  auto fldRec = model->MakeField<caf::StandardRecord>("rec");

  auto writer = ROOT::RNTupleWriter::Append(std::move(model), "cafRNTuple", file);

  int last_pc = 0;
  std::cout << "processed " << 0 << "/" << ents << " entries.";
  for (Long64_t i = 0; i < ents; ++i) {
    if (ch.GetEntry(i) <= 0 || SR == nullptr) {
      continue;
    }

    int pc = std::floor(float(i*100)/float(ents));
    if((last_pc!=pc) && !(pc%5)){
      last_pc = pc;
      std::cout << "\rprocessed " << i << "/" << ents << " entries.";
    }

    *fldRec = *SR;
    writer->Fill();
  }
  std::cout << "\rprocessed " << ents << "/" << ents << " entries.\n";
  return 0;
}

int addGlobalTree(int argc, char const *argv[], TFile &file, bool isfd) {

  int ifirst = 2;
  std::string globaltreepath = "globalTree";
  if(isfd){
    globaltreepath = "cafmaker/globalTree";
    ifirst++;
  }

  TChain ch_global(globaltreepath.c_str());

  for(int i = ifirst; i < argc; ++i){
    ch_global.Add(argv[i]);
  }

  caf::SRGlobal *srglobal = nullptr;
  if (!ch_global.GetBranch("global")) {
    std::cerr << "Error: branch 'global' not found in globalTree."
              << " Check input file content and loaded dictionaries." << std::endl;
    return 2;
  }

  ch_global.SetBranchStatus("*", 1);
  ch_global.SetBranchAddress("global", &srglobal);

  Long64_t ents = ch_global.GetEntries();
  if (ents <= 0) {
    std::cerr << "Error: no entries found in globalTree." << std::endl;
    return 3;
  }

  if (ch_global.GetEntry(0) <= 0 || srglobal == nullptr) {
    std::cerr << "Error: failed to read first entry from globalTree global branch."
              << " Dictionaries may be missing at runtime." << std::endl;
    return 4;
  }

  auto model = ROOT::RNTupleModel::Create();
  auto fldRec = model->MakeField<caf::SRGlobal>("global");



  auto writer = ROOT::RNTupleWriter::Append(std::move(model), "globalRNTuple", file);

  for (Long64_t i = 0; i < ents; ++i) {
    if (ch_global.GetEntry(i) <= 0 || srglobal == nullptr) {
      continue;
    }

    *fldRec = *srglobal;
    writer->Fill();
  }

  return 0;
}

int addFDmetaTree(int argc, char const *argv[], TFile &file) {
  TChain ch_meta("cafmaker/meta");

  for(int i = 3; i < argc; ++i){
    ch_meta.Add(argv[i]);
  }

  if (!ch_meta.GetBranch("pot")) {
    std::cerr << "Error: branch 'pot' not found in meta."
              << " Check input file content and loaded dictionaries." << std::endl;
    return 2;
  }
  double pot;
  int run, subrun;
  ch_meta.SetBranchAddress("pot", &pot);
  ch_meta.SetBranchAddress("run", &run);
  ch_meta.SetBranchAddress("subrun", &subrun);

  Long64_t ents = ch_meta.GetEntries();
  if (ents <= 0) {
    std::cerr << "Error: no entries found in meta." << std::endl;
    return 3;
  }

  if (ch_meta.GetEntry(0) <= 0) {
    std::cerr << "Error: failed to read first entry from meta global branch." << std::endl;
    return 4;
  }

  auto model = ROOT::RNTupleModel::Create();
  auto fpot = model->MakeField<double>("pot");
  auto frun = model->MakeField<int>("run");
  auto fsubrun = model->MakeField<int>("subrun");

  auto writer = ROOT::RNTupleWriter::Append(std::move(model), "meta", file);

  for (Long64_t i = 0; i < ents; ++i) {
    if (ch_meta.GetEntry(i) <= 0) {
      continue;
    }

    *fpot = pot;
    *frun = run;
    *fsubrun = subrun;
    writer->Fill();
  }

  return 0;
}

int main(int argc, char const *argv[]) {

  if (argc < 3) {
    std::cerr << "Usage: " << argv[0] << " <output rntuple file> <caf file(s)>" << std::endl;
    return 1;
  }

  std::string outfname = argv[1];

  bool isfd = false;
  if(outfname == "--fd"){
    outfname = argv[2];
    isfd = true;
  }

  auto file = std::make_unique<TFile>(outfname.c_str(), "UPDATE");

  int ret = convertCAFtoRNTuple(argc, argv, *file, isfd);
  if (ret != 0) {
    return ret;
  }

  ret = addGlobalTree(argc, argv, *file, isfd);
  if (ret == 2) { // older FD files didn't have a global tree, try to just copy
                  // the meta tree
    ret = addFDmetaTree(argc, argv, *file);
  }
  if (ret != 0) {
    return ret;
  }

  file->Close();

  return 0;
}
