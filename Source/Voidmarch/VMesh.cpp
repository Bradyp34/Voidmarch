#include "VMesh.h"

void FVMesh::Append(const FVMesh& Other,const FTransform& Transform)
{
    check(&Other!=this);
    const int32 Base=Vertices.Num();
    Vertices.Reserve(Base+Other.Vertices.Num());
    Normals.Reserve(Base+Other.Normals.Num());
    for(const FVector& V:Other.Vertices) Vertices.Add(Transform.TransformPosition(V));
    for(const FVector& N:Other.Normals) Normals.Add(Transform.TransformVectorNoScale(N));
    Colors.Append(Other.Colors);
    Indices.Reserve(Indices.Num()+Other.Indices.Num());
    for(int32 I:Other.Indices) Indices.Add(Base+I);
}
#include "Materials/MaterialInterface.h"
#include "GameFramework/Actor.h"

static FLinearColor SurfaceColor(uint32 C)
{
    FLinearColor L = FLinearColor::FromSRGBColor(FColor(C >> 16,C >> 8,C,255));
    L.A = ((C >> 24) & 255) / 255.f;
    return L;
}

void FVMesh::FlushBatch()
{
    if(!Batches || Vertices.IsEmpty()) return;
    auto& Next=Batches->AddDefaulted_GetRef();
    Next.Vertices=MoveTemp(Vertices);
    Next.Normals=MoveTemp(Normals);
    Next.Colors=MoveTemp(Colors);
    Next.Indices=MoveTemp(Indices);
}
void FVMesh::Tri(FVector A,FVector B,FVector C,uint32 Color)
{
    if(Batches && Vertices.Num()>=24576) FlushBatch();
    FVector N = ((B-A)^(C-A)).GetSafeNormal();
    if (N.IsZero()) return;
    int32 I=Vertices.Num();
    Vertices.Append({A,B,C});
    Indices.Append({I,I+2,I+1});
    FLinearColor L=SurfaceColor(Color);
    for(int32 K=0;K<3;K++) { Normals.Add(N); Colors.Add(L); }
}
void FVMesh::Quad(FVector A,FVector B,FVector C,FVector D,uint32 Color)
{
    if(Batches && Vertices.Num()>=24576) FlushBatch();
    int32 I=Vertices.Num();
    FVector N=((B-A)^(D-A)).GetSafeNormal();
    Vertices.Append({A,B,C,D});
    Indices.Append({I,I+2,I+1,I,I+3,I+2});
    FLinearColor L=SurfaceColor(Color);
    for(int32 K=0;K<4;K++) { Normals.Add(N); Colors.Add(L); }
}
void FVMesh::Box(FVector P,FVector S,uint32 C,FRotator Rot)
{
    FQuat Q=Rot.Quaternion();
    FVector Axes[3]={Q.GetAxisX()*S.X*.5,Q.GetAxisY()*S.Y*.5,Q.GetAxisZ()*S.Z*.5};
    for(int32 I=0;I<3;I++)
    {
        FVector A=Axes[I], B=Axes[(I+1)%3], D=Axes[(I+2)%3];
        Quad(P+A-B-D,P+A+B-D,P+A+B+D,P+A-B+D,C);
        Quad(P-A-B+D,P-A+B+D,P-A+B-D,P-A-B-D,C);
    }
}
void FVMesh::Tube(FVector A,FVector B,float R,float S,uint32 C,int32 N)
{
    FVector Z=(B-A).GetSafeNormal();
    if(Z.IsZero()) return;
    FVector X=(Z^(FMath::Abs(Z.Z)<.8?FVector::UpVector:FVector::ForwardVector)).GetSafeNormal();
    FVector Y=Z^X;
    FVector V=X;
    for(int32 I=1;I<=N;I++)
    {
        double T=UE_TWO_PI*I/N;
        FVector W=X*FMath::Cos(T)+Y*FMath::Sin(T);
        if(R>0 && S>0) Quad(A+V*R,A+W*R,B+W*S,B+V*S,C);
        else if(R>0) Tri(A+V*R,A+W*R,B,C);
        else Tri(A,B+W*S,B+V*S,C);
        if(R>0) Tri(A,A+W*R,A+V*R,C);
        if(S>0) Tri(B,B+V*S,B+W*S,C);
        V=W;
    }
}
void FVMesh::Oval(FVector P,FVector R,uint32 C,FRotator Rot,int32 N,int32 H)
{
    FQuat Q=Rot.Quaternion();
    auto At=[&](int I,int J){
        double A=UE_TWO_PI*I/N, B=UE_PI*(double(J)/H-.5);
        return P+Q.RotateVector(FVector(FMath::Cos(A)*FMath::Cos(B),FMath::Sin(A)*FMath::Cos(B),FMath::Sin(B))*R);
    };
    for(int J=0;J<H;J++) for(int I=0;I<N;I++)
    {
        auto A=At(I,J), B=At(I+1,J), D=At(I,J+1), E=At(I+1,J+1);
        if(J==0) Tri(A,E,D,C);
        else if(J+1==H) Tri(A,B,D,C);
        else Quad(A,B,E,D,C);
    }
}
UProceduralMeshComponent* FVMesh::Attach(USceneComponent* Parent,bool bShadow) const
{
    UProceduralMeshComponent* M=NewObject<UProceduralMeshComponent>(Parent->GetOwner());
    M->SetupAttachment(Parent);
    M->SetCanEverAffectNavigation(false);
    M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    M->SetCastShadow(bShadow);
    M->SetGenerateOverlapEvents(false);
    M->RegisterComponent();
    Apply(M);
    return M;
}
void FVMesh::Apply(UProceduralMeshComponent* M) const
{
    if(Vertices.IsEmpty()){ M->ClearAllMeshSections(); return; }
    static TWeakObjectPtr<UMaterialInterface> Material;
    if(!Material.IsValid()) Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Surface/M_Composite.M_Composite"));
    M->SetMaterial(0,Material.Get());
    M->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,{},Colors,{},false,false);
}
