#include "../../src/eiem_author_resource_metadata.h"
#include "../../src/eiem_author_resource_file.h"
#include <fstream>
#include <iostream>

using namespace EiemDirectory;
namespace M=EiemAuthorResourceMetadata;
namespace D=EiemRuntimeAuthorDirectory;

static Bytes LegacyDuplicateShapeBindings(bool conflict){
  auto w=M::Start(6);w.N(1);w.N(2);w.S("$shape_mesh0");w.D(0);w.S("$shape_mesh1");w.D(0);
  w.N(0);w.N(0);w.N(2);
  auto binding=[&](const char* variable,unsigned key){w.S("KeyShape9fbd721b8bdb4c82Increase");w.S(variable);w.S("hold");w.N(key);w.N(0);w.D(1);w.S("Vagina Open");w.N(1);w.D(1);};
  binding("$shape_mesh0",38);binding("$shape_mesh1",conflict?39:38);
  w.N(0);w.N(0);w.N(0);w.N(0);w.N(0);return std::move(w.b);
}

// Golden pre-v2.0.28 wire bytes using raw numeric EiemExpression::Op values:
// ($outfit == 1) && ($mask != 2) -> And(10), Equal(4), Var(1), Num(0), NotEqual(5), Var(1), Num(0).
static Bytes LegacyKeySwitchWireOpcodes(){
  auto w=M::Start(6);
  w.N(1); // keySwitchEnabled
  w.N(2); w.S("$mask"); w.D(0); w.S("$outfit"); w.D(0); // defaults
  w.N(0); // persistent
  w.N(0); // controls
  w.N(1); // bindings
  w.S("KeyOutfit"); w.S("$outfit"); w.S("cycle"); w.N(0x31); w.N(0); w.D(1); w.S("Outfit"); w.N(2); w.D(0); w.D(1);
  w.N(1); // parts
  w.S("PartOutfit");
  auto emitNode=[&](uint64_t op,double num,const char* var){ w.N(1); w.N(op); w.D(num); w.S(var); };
  auto emitNull=[&](){ w.N(0); };
  // Pre-order DFS matching Writer::Expr (pushes right then left -> pops left first):
  // And(10) -> left=Equal(4) -> left=Var("$outfit"), right=Num(1); right=NotEqual(5) -> left=Var("$mask"), right=Num(2)
  emitNode(10,0,"");          // And
  emitNode(4,0,"");           // Equal
  emitNode(1,0,"$outfit");    emitNull(); emitNull();
  emitNode(0,1.0,"");         emitNull(); emitNull();
  emitNode(5,0,"");           // NotEqual
  emitNode(1,0,"$mask");      emitNull(); emitNull();
  emitNode(0,2.0,"");         emitNull(); emitNull();
  w.N(0); // part shapes
  w.N(0); // animations
  w.N(0); // materialAnimations
  w.N(0); // materialTracks
  w.N(0); // effects
  return std::move(w.b);
}

int main(int argc,char** argv){try{
  if(argc==2){
    std::ifstream input(argv[1],std::ios::binary);Require(bool(input),"cannot open controls resource");
    Bytes bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    auto read=[&](size_t at,unsigned char* output,size_t size){
      Require(at<=bytes.size()&&size<=bytes.size()-at,"controls read exceeds file");
      if(size)memcpy(output,bytes.data()+at,size);
    };
    auto layout=EiemAuthorResourceFile::Parse(bytes.size(),read);Require(layout.kind==6,"resource is not Controls");
    auto controls=M::DecodeControls(EiemAuthorResourceFile::ReadMetadata(layout,read));
    std::cout<<"PASS controls bindings="<<controls.bindings.size()<<" defaults="<<controls.defaults.size()<<'\n';
    for(const auto& binding:controls.bindings)std::cout<<binding.id<<" variable="<<binding.variable<<
      " vk="<<binding.key.vk<<" modifiers="<<binding.key.modifiers<<" speed="<<binding.speed<<
      " values="<<binding.values.size()<<" type="<<binding.type<<'\n';
    return 0;
  }
  D::MeshAsset mesh;mesh.part="PartBody";mesh.file="meshes/body.mesh";mesh.path="assets/body.mesh";
  mesh.marker="Body";mesh.hash=std::string(64,'A');mesh.material="MaterialBody";mesh.vertices=3;mesh.indices=3;
  mesh.fields={"m_IndexBuffer","m_Name","m_VertexData"};
  auto meshRoundtrip=M::DecodeMesh(M::EncodeMesh(mesh));
  Require(meshRoundtrip.part==mesh.part&&meshRoundtrip.fields==mesh.fields&&meshRoundtrip.vertices==3,
    "Mesh author metadata roundtrip differs");

  Bytes nativeMesh{'N','A','T','I','V','E'};
  Bytes authorMesh{'E','F','F','M','E','S','H',0,6,0,0,0};
  mesh.nativeBytes=nativeMesh.size();mesh.authorBytes=authorMesh.size();
  auto authorHash=Sha(authorMesh.data(),authorMesh.size());
  mesh.authorHash=Hex(authorHash.data(),authorHash.size());
  Bytes meshPayload=nativeMesh;meshPayload.insert(meshPayload.end(),authorMesh.begin(),authorMesh.end());
  auto meshFile=EiemAuthorResourceFile::Encode(1,M::EncodeMesh(mesh),meshPayload);
  auto meshRead=[&](size_t at,unsigned char* output,size_t size){
    Require(at<=meshFile.size()&&size<=meshFile.size()-at,"Mesh author resource read exceeds file");
    memcpy(output,meshFile.data()+at,size);
  };
  auto meshLayout=EiemAuthorResourceFile::Parse(meshFile.size(),meshRead);
  auto describedMesh=M::DecodeMesh(EiemAuthorResourceFile::ReadMetadata(meshLayout,meshRead));
  Require(meshLayout.kind==1&&describedMesh.nativeBytes==nativeMesh.size()&&
      describedMesh.authorBytes==authorMesh.size()&&
      describedMesh.nativeBytes+describedMesh.authorBytes==meshLayout.payloadBytes,
    "Mesh native/editable resource extents differ");
  Bytes recoveredAuthor(describedMesh.authorBytes);
  meshRead(meshLayout.payloadOffset+describedMesh.nativeBytes,recoveredAuthor.data(),recoveredAuthor.size());
  auto recoveredHash=Sha(recoveredAuthor.data(),recoveredAuthor.size());
  Require(recoveredAuthor==authorMesh&&Hex(recoveredHash.data(),recoveredHash.size())==describedMesh.authorHash,
    "Mesh editable author snapshot does not roundtrip with its native resource");

  D::MaterialEntry material;material.id="MaterialBody";material.file="materials/body.effres";
  material.hash=std::string(64,'B');material.source={"assets/base/body.mat","BaseMaterial"};
  std::string authorText="format=EFFMAT\nversion=1\noverrides=true\nsource=assets/base/body.mat\nname=BaseMaterial\nfloat._Gloss=.4\n";
  Bytes authorMaterial(authorText.begin(),authorText.end());material.authorBytes=authorMaterial.size();
  auto materialAuthorHash=Sha(authorMaterial.data(),authorMaterial.size());material.hash=Hex(materialAuthorHash.data(),materialAuthorHash.size());
  auto materialRoundtrip=M::DecodeMaterial(M::EncodeMaterial(material));
  Require(materialRoundtrip.source.path==material.source.path&&materialRoundtrip.source.asset==material.source.asset&&
      materialRoundtrip.authorBytes==authorMaterial.size()&&materialRoundtrip.hash==material.hash,
    "sparse Material edit metadata roundtrip differs");
  Bytes materialPayload=authorMaterial;
  auto materialFile=EiemAuthorResourceFile::Encode(2,M::EncodeMaterial(material),materialPayload);
  auto materialRead=[&](size_t at,unsigned char* output,size_t size){
    Require(at<=materialFile.size()&&size<=materialFile.size()-at,"Material author resource read exceeds file");
    memcpy(output,materialFile.data()+at,size);
  };
  auto materialLayout=EiemAuthorResourceFile::Parse(materialFile.size(),materialRead);
  auto describedMaterial=M::DecodeMaterial(EiemAuthorResourceFile::ReadMetadata(materialLayout,materialRead));
  Require(materialLayout.kind==2&&describedMaterial.authorBytes==materialLayout.payloadBytes,
    "Material edit resource extent differs");
  Bytes recoveredMaterial(describedMaterial.authorBytes);
  materialRead(materialLayout.payloadOffset,recoveredMaterial.data(),recoveredMaterial.size());
  auto recoveredMaterialHash=Sha(recoveredMaterial.data(),recoveredMaterial.size());
  Require(recoveredMaterial==authorMaterial&&Hex(recoveredMaterialHash.data(),recoveredMaterialHash.size())==describedMaterial.hash,
    "sparse Material edits do not roundtrip independently of native game data");

  D::Auxiliary physics;physics.id="ResourcePhysics";physics.file="resources/physics.bin";
  physics.hash=std::string(64,'D');physics.kind=5;physics.bytes=80;
  physics.authorBytes=128;physics.authorHash=std::string(64,'E');
  physics.targets.insert({"assets/body.mesh","Body"});
  auto physicsRoundtrip=M::DecodeAuxiliary(M::EncodeAuxiliary(physics),4);
  Require(physicsRoundtrip.targets.size()==1&&
      !(*physicsRoundtrip.targets.begin()<*physics.targets.begin())&&
      !(*physics.targets.begin()<*physicsRoundtrip.targets.begin())&&physicsRoundtrip.bytes==80&&
      physicsRoundtrip.authorBytes==128&&physicsRoundtrip.authorHash==physics.authorHash,
    "Physics metadata roundtrip differs");
  EiemAuthorControlMetadata::State controls;
  auto controlsRoundtrip=M::DecodeControls(M::EncodeControls(controls));
  Require(controlsRoundtrip.defaults.empty(),"controls metadata roundtrip differs");
  auto legacyControls=M::DecodeControls(LegacyDuplicateShapeBindings(false));
  Require(legacyControls.bindings.size()==2&&legacyControls.bindings[0].id!=legacyControls.bindings[1].id&&
      legacyControls.bindings[0].variable=="$shape_mesh0"&&legacyControls.bindings[1].variable=="$shape_mesh1"&&
      legacyControls.bindings[0].key.vk==legacyControls.bindings[1].key.vk&&
      legacyControls.bindings[0].values==legacyControls.bindings[1].values,
    "legacy shared-shape key bindings were not normalized without changing behavior");
  bool conflictingLegacyRejected=false;try{M::DecodeControls(LegacyDuplicateShapeBindings(true));}
    catch(const std::runtime_error&){conflictingLegacyRejected=true;}
  Require(conflictingLegacyRejected,"legacy duplicate binding ID with conflicting key semantics was accepted");
  auto legacyWire=M::DecodeControls(LegacyKeySwitchWireOpcodes());
  Require(legacyWire.parts.count("PartOutfit")==1&&legacyWire.parts.at("PartOutfit").visible!=nullptr,
    "legacy controls.effres binary key-switch visibility failed to decode");
  const auto& vis=*legacyWire.parts.at("PartOutfit").visible;
  Require(vis.op==EiemExpression::And&&vis.left&&vis.left->op==EiemExpression::Equal&&
          vis.right&&vis.right->op==EiemExpression::NotEqual,
    "legacy controls.effres wire opcodes decoded to wrong EiemExpression::Op");
  Require(vis.Evaluate({{"$outfit",0},{"$mask",0}})==0.0 &&
          vis.Evaluate({{"$outfit",1},{"$mask",0}})==1.0 &&
          vis.Evaluate({{"$outfit",1},{"$mask",2}})==0.0,
    "legacy controls.effres visibility expression evaluation differs");
  std::string effectAuthorHash(64,'F');
  auto effectAuthor=M::DecodeEffectAuthor(M::EncodeEffectAuthor(
    "ResourceEffectAuthor_Test","effects/author/test.effres",256,effectAuthorHash));
  Require(effectAuthor.id=="ResourceEffectAuthor_Test"&&effectAuthor.bytes==256&&
    effectAuthor.hash==effectAuthorHash,"Effect author metadata roundtrip differs");
  std::cout<<"PASS typed Mesh, Material, auxiliary, Effect author and controls metadata roundtrip\n";
  return 0;
}catch(const std::exception& error){std::cerr<<"FAIL: "<<error.what()<<'\n';return 1;}}
